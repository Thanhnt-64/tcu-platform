#!/usr/bin/env python3
"""Separate-process verification using the real C++ native typed client.

Only the Python standard library is used. Keys stay in child environments;
reports contain case summaries and public status, never mutation tokens/logs.
"""
import argparse
import json
import os
from pathlib import Path
import queue
import secrets
import signal
import subprocess
import sys
import tempfile
import threading
import time
import uuid

ROOT = Path(__file__).resolve().parents[1]


def require(value, message):
    if not value:
        raise AssertionError(message)


class Harness:
    def __init__(self, build, output):
        self.build = build.resolve()
        self.output = output
        self.children = []
        self.results = []
        self.registry = {actor: (role, str(uuid.uuid4()), secrets.token_hex(32).upper())
                         for actor, role in {'power': 'POWER_SERVICE',
                                            'network': 'CONNECTIVITY_SERVICE',
                                            'vehicle': 'VEHICLE_SERVICE',
                                            'fixture': 'TEST_ADMIN',
                                            'reader': 'CORE_CONSUMER',
                                            'owner': 'POWER_CLIENT'}.items()}
        self.port = None

    def env(self, actor=None, folder=None, extra=None):
        result = dict(os.environ)
        result.pop('TCU_ID', None)
        result.pop('TCU_AUTH_CONFIG', None)
        result.update(IPC_LOG_CONSOLE='0', IPC_LOG_LEVEL='INFO',
                      IPC_LOG_DIR=str((folder or self.output)/'logs'))
        if actor:
            result['TCU_ID'] = actor
            result['TCU_AUTH_CONFIG'] = '\n'.join(' '.join((name, *record))
                                                 for name, record in self.registry.items())
        result.update(extra or {})
        return result

    def start(self, label, program, actor=None, extra=None, ready=None):
        folder = self.output/f'{len(self.children):02d}-{label}'
        folder.mkdir()
        child = subprocess.Popen([str(item) for item in program], cwd=folder,
                                 env=self.env(actor, folder, extra), stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, text=True)
        lines = queue.Queue()
        history = []

        def consume():
            for line in child.stdout:
                line = line.rstrip()
                history.append(line)
                lines.put(line)
            lines.put(None)

        reader = threading.Thread(target=consume, daemon=True)
        reader.start()
        entry = dict(process=child, reader=reader, lines=lines, history=history, label=label)
        self.children.append(entry)
        if ready:
            deadline = time.monotonic()+10
            while time.monotonic() < deadline:
                try:
                    line = lines.get(timeout=max(.01, deadline-time.monotonic()))
                except queue.Empty:
                    break
                if line is None:
                    break
                if line.startswith(ready):
                    entry['ready_line'] = line
                    return entry
            raise AssertionError(f'{label} failed readiness: '+repr(history[-3:]))
        return entry

    def stop(self, child):
        process = child['process']
        started = time.monotonic()
        if process.poll() is None:
            process.send_signal(signal.SIGTERM)
            try:
                process.wait(timeout=6)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)
                raise AssertionError(child['label']+' exceeded graceful stop allowance')
        child['reader'].join(timeout=1)
        return (time.monotonic()-started)*1000, process.returncode

    def cli(self, mode, actor='reader', timeout=15):
        completed = subprocess.run([str(self.build/'core-services-cli'), str(self.port), mode],
                                   cwd=self.output, env=self.env(actor), capture_output=True,
                                   text=True, timeout=timeout)
        require(completed.returncode == 0,
                f'{mode} exit{completed.returncode}: '+completed.stderr.strip())
        return completed.stdout

    def status(self, mode='status'):
        return dict(line.split('=', 1) for line in self.cli(mode).splitlines() if '=' in line)

    def eventually(self, check, seconds=2):
        deadline = time.monotonic()+seconds
        while time.monotonic() < deadline:
            value = check()
            if value:
                return value
            time.sleep(.05)
        raise AssertionError('State did not reach expected result before deadline')

    def case(self, identifier, action):
        start = time.monotonic()
        try:
            detail = action()
        except Exception as error:
            self.results.append(dict(id=identifier, status='FAIL', detail=str(error),
                                     elapsed_ms=round((time.monotonic()-start)*1000, 2)))
            raise
        else:
            self.results.append(dict(id=identifier, status='PASS', detail=detail,
                                     elapsed_ms=round((time.monotonic()-start)*1000, 2)))
            print('PASS', identifier, detail, flush=True)

    def run(self):
        driver = self.start('driver', [self.build/'driver', 0], ready='READY driver ')
        self.port = driver['ready_line'].split()[-1]
        power = self.start('power', [self.build/'power-service', self.port], 'power', ready='READY tcu.power ')
        network = self.start('network', [self.build/'connectivity-service', self.port], 'network',
                             {'TCU_NETWORK_BACKEND': 'fixture'}, 'READY tcu.connectivity ')
        vehicle = self.start('vehicle', [self.build/'vehicle-data-service', self.port], 'vehicle', ready='READY tcu.vehicle ')
        self.case('CORE-IPC-01', lambda: self.readonly())
        self.case('CORE-IPC-02', lambda: self.observers())
        fixture = self.start('fixture', [self.build/'core-services-cli', self.port, 'fixture'], 'fixture', ready='READY core-fixture')
        self.case('CORE-IPC-03', lambda: self.live())
        self.case('CORE-IPC-04', lambda: self.owner())
        self.case('CORE-IPC-05', lambda: self.failover())
        self.case('CORE-IPC-06', lambda: self.dependency_loss(power))
        self.stop(fixture)
        self.case('CORE-IPC-07', lambda: self.shutdown(vehicle, network))
        self.case('CORE-IPC-08', lambda: self.linux_scope_guard())
        self.case('CORE-IPC-09', lambda: self.missing_credentials())

    def readonly(self):
        status = self.status()
        require(status['power.input_connected'] == '0' and status['vehicle.speed'] == 'UNAVAILABLE',
                'Startup fabricated current signal')
        output = self.cli('test-readonly')
        require('PASS native three-service reads' in output, 'Read-only fixture assertion absent')
        return 'real three native services; startup unavailable, read roles, forbidden fixture writes and schema rejection'

    def observers(self):
        output = self.cli('test-observers', 'fixture')
        for expected in ('PASS native Observe initial-before-successor',
                         'PASS native reverse callbacks',
                         'PASS slow native consumer closure'):
            require(expected in output, 'Observer test group missing: '+expected)
        return 'actual reverse typed callbacks; initial fence/final successor, heartbeat,8+1 cap and slow-consumer resync'

    def live(self):
        def verify():
            status = self.status()
            return status if status.get('vehicle.ignition_authority') == '1' and status.get('network.simulated') == '2' else None
        status = self.eventually(verify, 2)
        require(float(status['vehicle.speed']) == 60 and float(status['vehicle.fuel']) == 50,
                'Actual frame/projection values incorrect')
        require(status['network.available'] == '0' and status['network.verified'] == '0',
                'Policy fixture falsely claimed Linux route proof')
        return 'CAN speed60/fuel50, current Power projection; simulated WiFi selection never marks Linux AVAILABLE'

    def owner(self):
        require('PASS native hold ownership path' in self.cli('test-owner', 'owner'), 'Owner test group absent')
        self.cli('leave-hold', 'owner')
        require(self.status()['power.holds'] == '1', 'Owner disconnect removed/extended unexpected hold')
        self.eventually(lambda: self.status()['power.holds'] == '0', 1.5)
        return 'real500ms TTL, exact replay/current validity, concurrent same-ID single grant, release and owner-disconnect expiry'

    def failover(self):
        self.cli('wifi-down', 'fixture')
        self.eventually(lambda: self.status()['network.simulated'] == '3', 2)
        status = self.status()
        require(status['network.available'] == '0', 'Fallback label treated as kernel effect')
        self.cli('wifi-up', 'fixture')
        return 'observed link loss chooses cellular immediately; fixture effect remains explicitly simulated'

    def dependency_loss(self, power):
        before = self.status('vehicle-status')
        require(before['vehicle.ignition_history'] == '1', 'Missing historical Power assessment')
        _, code = self.stop(power)
        require(code == 0, 'Power stop failed')
        status = self.eventually(lambda: self.status('vehicle-status')
                                 if self.status('vehicle-status')['vehicle.ignition_current'] == '0' else None, 1.5)
        require(status['vehicle.ignition_history'] == '1' and status['vehicle.speed'] != 'UNAVAILABLE',
                'Power loss erased history or blocked numeric signal read')
        return 'Power process stops; Vehicle current authority clears, last-known remains, speed/fuel API stays live'

    def shutdown(self, vehicle, network):
        timings = []
        for child in (vehicle, network):
            elapsed, code = self.stop(child)
            require(code == 0, child['label']+' failed graceful stop')
            timings.append(child['label']+f' {elapsed:.1f}ms')
        return 'actual process stop with callbacks/dependency loss: '+', '.join(timings)+'; not universal hard real-time proof'

    def linux_scope_guard(self):
        before = Path('/proc/net/route').read_bytes()
        network = self.start('network-linux-scope', [self.build/'connectivity-service', self.port], 'network',
                             {'TCU_NETWORK_BACKEND': 'linux', 'TCU_NETWORK_NAMESPACE': '/run/netns/tcu-core'},
                             'READY tcu.connectivity ')
        vehicle = self.start('vehicle-scope-read', [self.build/'vehicle-data-service', self.port], 'vehicle', ready='READY tcu.vehicle ')
        power = self.start('power-scope-read', [self.build/'power-service', self.port], 'power', ready='READY tcu.power ')
        status = self.status()
        require(status['network.ready'] == '0' and status['network.available'] == '0',
                'Unpinned/unprivileged Linux backend became ready')
        require(Path('/proc/net/route').read_bytes() == before, 'Host route mutated')
        self.stop(network)
        self.stop(vehicle)
        self.stop(power)
        return 'Linux backend outside pinned scope fails closed; host route bytes unchanged, no fallback to fake route'

    def missing_credentials(self):
        completed = subprocess.run([str(self.build/'power-service'), str(self.port)],
                                   cwd=self.output, env=self.env(), capture_output=True, text=True, timeout=5)
        require(completed.returncode != 0 and 'READY tcu.power' not in completed.stdout,
                'Missing credentials published service')
        return 'no trusted identity: startup rejected before publication'

    def cleanup(self):
        for child in reversed(self.children):
            try:
                self.stop(child)
            except Exception:
                pass
            if child['process'].stdout:
                child['process'].stdout.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=ROOT/'build/diagnostic/bin')
    parser.add_argument('--report', type=Path, default=ROOT/'build/core-services/integration-report.json')
    parser.add_argument('--keep-artifacts', type=Path)
    args = parser.parse_args()
    (ROOT/'build/core-services').mkdir(parents=True, exist_ok=True)
    folder = args.keep_artifacts or Path(tempfile.mkdtemp(prefix='run-', dir=ROOT/'build/core-services'))
    folder.mkdir(parents=True, exist_ok=True)
    harness = Harness(args.build_dir, folder.resolve())
    code = 0
    try:
        harness.run()
    except Exception as error:
        print('FAIL', error, file=sys.stderr)
        code = 1
    finally:
        harness.cleanup()
        data = dict(profile='PWR-SIM-1 + VD-SIM-1 + NET-POLICY-FIXTURE',
                    tests=harness.results, status='FAIL' if code else 'PASS',
                    credential_policy='ephemeral environment only; no key/token values in report',
                    review='main-authored tests/self-review; not independent verification',
                    linux_route_acceptance='NOT_RUN by this fixture suite; use the capability-gated host runner')
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(data, indent=2)+'\n')
        print('Report:', args.report)
    return code


if __name__ == '__main__':
    sys.exit(main())
