#!/usr/bin/env python3
"""Real native SLDD daemon/CLI integration. Stdlib only; no credential logs."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import signal
import subprocess
import tempfile
import time
from check_core_services import Harness, ROOT, require
from diagnostic_test_client import RawClient


class SlddHarness(Harness):
    def __init__(self, build, output):
        super().__init__(build, output)
        self.suspended = None

    def command(self, args, actor='client', code=0, budget=5000):
        run = subprocess.run([str(self.build/'tcu-cli'), '--driver-port', str(self.port),
                              '--timeout-ms', str(budget), *args], cwd=self.output,
                             env=self.env(actor), capture_output=True, text=True, timeout=budget/1000+3)
        require(run.returncode == code, f'CLI {args[:2]} exit{run.returncode}: {run.stdout[:250]} {run.stderr[:150]}')
        return run.stdout

    def start_daemon(self, actor='sldd'):
        return self.start(actor, [self.build/'sldd-daemon', self.port], actor, ready='READY tcu.sldd ')

    def discover(self):
        text = self.command(['list'])
        for name in ('power.get-context', 'power.list-holds', 'ada.request', 'ada.get-stats'):
            require(name in text, 'Missing registered command '+name)
        require('status=OK' in self.command(['list'], 'reader'), 'Internal caller still blocked')
        return 'one daemon publishes four commands before business dependencies exist; no credential configuration'

    def invalid(self):
        for args, expected in [(['missing', 'command'], 'UNKNOWN_COMMAND'),
                               (['power', 'get-context', 'extra'], 'INVALID_ARGUMENTS'),
                               (['ada', 'request', 'CURRENT_TCU', 'XX'], 'INVALID_ARGUMENTS'),
                               (['ada', 'request', 'CURRENT_TCU', '22F190', 'BAD'], 'INVALID_ARGUMENTS'),
                               (['ada', 'get-stats', 'extra'], 'INVALID_ARGUMENTS')]:
            require(expected in self.command(args, code=2), 'Wrong pre-dispatch rejection')
        self.command(['ada', 'request', 'CURRENT_TCU', 'A'*8191], code=1)
        return 'unknown/arity/HEX/addressing/oversize errors rejected with no service available'

    def power(self):
        unavailable = self.command(['power', 'get-context'], code=2, budget=500)
        require(any(x in unavailable for x in ('SERVICE_UNAVAILABLE', 'DEADLINE_EXCEEDED')), 'Missing provider falsely succeeded')
        power = self.start('power', [self.build/'power-service', self.port], 'power', ready='READY tcu.power ')
        first = self.command(['power', 'get-context'])
        require('supply=UNKNOWN' in first and 'ignition=UNAVAILABLE' in first, 'Power startup facts changed')
        require('holds=0' in self.command(['power', 'list-holds']), 'Power list did not reach owner')
        self.stop(power)
        self.command(['power', 'get-context'], code=2, budget=500)
        self.start('power-restart', [self.build/'power-service', self.port], 'power', ready='READY tcu.power ')
        second = self.command(['power', 'get-context'])
        generation = lambda text: next(line for line in text.splitlines() if line.startswith('generation='))
        require(generation(first) != generation(second), 'Provider restart not re-resolved')
        return 'real Power GetPowerContext/ListHolds; provider missing/restart recovers in same SLDD process'

    def local(self):
        self.diag = self.start('diagnostic', [self.build/'diagnostic-service', self.port], 'diag',
                               {'TCU_DIAG_STATE_DIR': str(self.output/'diagnostic-state')}, 'READY tcu.diagnostic ')
        self.start('remote', [self.build/'remotediag-service', self.port], 'remote', ready='READY tcu.remotediag ')
        self.start('ada', [self.build/'ada-service', self.port], 'ada', ready='READY tcu.ada ')
        result = self.command(['ada', 'request', 'CURRENT_TCU', '22f190'])
        require('response=CURRENT_TCU:62F19054435544454D4F30303030303030303031' in result, 'Local VIN bytes/source mismatch')
        rpc = next(line.split('=', 1)[1] for line in result.splitlines() if line.startswith('request_id='))
        require('ada_request_id='+rpc in result, 'Logical ID not preserved across SLDD')
        negative = self.command(['ada', 'request', 'CURRENT_TCU', '22DEAD'], code=2)
        require('7F2231' in negative and 'ECU_NEGATIVE_RESPONSE' in negative, 'NRC converted to success or lost')
        unsupported = self.command(['ada', 'request', 'CURRENT_TCU', '99', 'FUNCTIONAL'], code=2)
        require('UNSUPPORTED_OPERATION' in unsupported, 'ADA operation policy bypassed')
        functional = self.command(['ada', 'request', 'CURRENT_TCU', '22F190', 'FUNCTIONAL'])
        require('response=CURRENT_TCU:62F190' in functional, 'Functional addressing not forwarded')
        suppressed = self.command(['ada', 'request', 'CURRENT_TCU', '1981FF'])
        require('suppressed=true' in suppressed and 'response=' not in suppressed, 'Suppression fabricated response')
        return 'CLI->SLDD->ADA->Remote->Diagnostic real local VIN/NRC/functional suppression; same logical ID'

    def concurrent_stop(self):
        raw = RawClient(int(self.port), 'admin')
        try:
            self.diag['process'].send_signal(signal.SIGSTOP)
            self.suspended = self.diag
            with ThreadPoolExecutor(max_workers=1) as pool:
                future = pool.submit(self.command, ['ada', 'request', 'CURRENT_TCU', '22F190'])
                def active():
                    return raw.call('tcu.ada', 0x1101, {'operation': 'GetStats', 'call_deadline_mono_ns': time.monotonic_ns()+500000000})['active']
                self.eventually(active, 1.5)
                require('status=OK' in self.command(['power', 'get-context']), 'Blocked ADA serialized Power module')
                require('dispatch_count=' in self.command(['ada', 'get-stats']), 'Stats requires a separate role/profile')
                self.daemon['process'].send_signal(signal.SIGTERM)
                time.sleep(.1)
                require(self.daemon['process'].poll() is None, 'Daemon destroyed active module')
                require('STOPPING' in self.command(['power', 'list-holds'], code=2), 'Stop admission remained open')
                self.diag['process'].send_signal(signal.SIGCONT)
                self.suspended = None
                require('status=OK' in future.result(timeout=6), 'In-flight call lost during drain')
            self.daemon['process'].wait(timeout=3)
            require(self.daemon['process'].returncode == 0, 'Daemon stop failed')
        finally:
            raw.close()
            if self.suspended:
                self.suspended['process'].send_signal(signal.SIGCONT)
                self.suspended = None
        return 'observed ADA active while Diagnostic paused; Power progresses; stop rejects new work and drains in-flight request'

    def internal_profile(self):
        daemon = self.start_daemon()
        for actor in ('client', 'admin', 'reader'):
            require('status=OK' in self.command(['ada', 'get-stats'], actor), 'Internal caller denied stats')
            require('holds=0' in self.command(['power', 'list-holds'], actor), 'Internal caller denied Power read')
        require('response=CURRENT_TCU:62F190' in self.command(['ada', 'request', 'CURRENT_TCU', '22F190'], 'admin'), 'Request and stats cannot coexist')
        _, code = self.stop(daemon)
        require(code == 0, 'Daemon stop failed')
        return 'all four APIs in one daemon with no roles or credential environment'

    def isolation(self):
        symbols = subprocess.check_output(['nm', '-C', self.build/'sldd-daemon'], text=True)
        require('tcu::ada::service::ADAMgr' not in symbols and 'tcu::power::service::PowerMgr' not in symbols, 'Business implementation linked into SLDD')
        for binary in ('ada-service', 'power-service'):
            symbols = subprocess.check_output(['nm', '-C', self.build/binary], text=True)
            require('SlddModule' not in symbols, 'SLDD pulled into business binary')
        return 'binary symbol inspection: daemon links public Proxy objects only; business executables exclude SLDD modules'

    def run(self):
        driver = self.start('driver', [self.build/'driver', 0], ready='READY driver ')
        self.port = driver['ready_line'].split()[-1]
        self.daemon = self.start_daemon()
        for name, action in [('SLDD-01', self.discover), ('SLDD-02', self.invalid), ('SLDD-03', self.power),
                             ('SLDD-04', self.local), ('SLDD-05', self.concurrent_stop),
                             ('SLDD-06', self.internal_profile), ('SLDD-07', self.isolation)]:
            self.case(name, action)

    def cleanup(self):
        if self.suspended:
            self.suspended['process'].send_signal(signal.SIGCONT)
            self.suspended = None
        super().cleanup()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=ROOT/'build/diagnostic/bin')
    parser.add_argument('--report', type=Path, default=ROOT/'build/sldd/report.json')
    parser.add_argument('--keep-artifacts', type=Path)
    args = parser.parse_args()
    (ROOT/'build/sldd').mkdir(parents=True, exist_ok=True)
    folder = args.keep_artifacts or Path(tempfile.mkdtemp(prefix='run-', dir=ROOT/'build/sldd'))
    folder.mkdir(parents=True, exist_ok=True)
    harness = SlddHarness(args.build_dir, folder.resolve())
    code = 0
    try:
        harness.run()
    except Exception as e:
        print('FAIL', e, flush=True)
        code = 1
    finally:
        harness.cleanup()
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(status='FAIL' if code else 'PASS', cases=harness.results,
            review='main authored/tested/self-reviewed; no independent or target acceptance',
            credentials='none; native caller-session context only'), indent=2)+'\n')
    return code


if __name__ == '__main__':
    raise SystemExit(main())
