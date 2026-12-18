#!/usr/bin/env python3
"""Start the real V1 process chain, issue one tester request, then stop it.

Development launcher: ephemeral HMAC keys stay in child environments. No key
file is written; no network interface or host configuration is changed.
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


def main(*, with_local=False, default_target='ECU_A'):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=Path('build/v1'))
    parser.add_argument('--uds', action='append', help='Repeat to execute requests in one service lifetime')
    parser.add_argument('--target', default=default_target)
    parser.add_argument('--functional', action='store_true')
    parser.add_argument('--deadline-ms', type=int, default=14000)
    args = parser.parse_args()
    if not 1000 <= args.deadline_ms <= 15000:
        parser.error('deadline-ms must be1000..15000')
    root = Path(__file__).resolve().parents[1]
    base = args.build_dir.resolve()
    executables = [base/'binder/driver', base/'mcu-service', base/'remotediag-service',
                   base/'ada-service', base/'v1-client']
    if with_local:
        executables.append(base/'diagnostic-service')
    if any(not file.is_file() for file in executables):
        parser.error('missing binaries; run make build-diagnostic-v1 first')
    roles = {'tester': 'TESTER', 'ada': 'NETWORK_MANAGER', 'remote': 'DIAG_BRIDGE', 'mcu': 'SERVICE'}
    if with_local:
        roles['diag'] = 'SERVICE'
    registry = {actor: {'role': role, 'instance': str(uuid.uuid4()), 'key': secrets.token_hex(32)}
                for actor, role in roles.items()}
    trusted = {'tester': ['tester'], 'ada': ['ada', 'tester'],
               'remote': ['remote', 'ada'], 'mcu': ['mcu', 'ada', 'remote']}
    trusted['diag'] = ['diag', 'remote']
    runs = base/'runs'
    runs.mkdir(parents=True, exist_ok=True)
    artifacts = Path(tempfile.mkdtemp(prefix='demo-', dir=runs))
    processes = []
    readers = []

    def environment(actor=None):
        env = {**os.environ, 'IPC_LOG_DIR': str(artifacts/'logs'), 'IPC_LOG_CONSOLE': '0'}
        env.pop('TCU_V1_ID', None)
        env.pop('TCU_V1_AUTH_JSON', None)
        if actor:
            env.update(TCU_V1_ID=actor, TCU_V1_AUTH_JSON=json.dumps(
                {name: registry[name] for name in trusted[actor]}))
        return env

    def start(command, prefix, actor=None, extra=None):
        proc = subprocess.Popen([str(x) for x in command], cwd=artifacts,
                                env={**environment(actor), **(extra or {})}, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        processes.append(proc)
        lines = queue.Queue(maxsize=256)

        def drain():
            for line in proc.stdout:
                try:
                    lines.put_nowait(line.rstrip())
                except queue.Full:
                    pass
            try:
                lines.put_nowait(None)
            except queue.Full:
                pass

        reader = threading.Thread(target=drain, daemon=True)
        readers.append((proc, reader))
        reader.start()
        until = time.monotonic()+10
        while time.monotonic() < until:
            try:
                line = lines.get(timeout=max(.01, until-time.monotonic()))
            except queue.Empty:
                break
            if line is None:
                break
            if line.startswith(prefix):
                print(line, file=sys.stderr)
                return line
        raise RuntimeError(f'{prefix.strip()} not ready, exit={proc.poll()}')

    try:
        port = start([executables[0], 0], 'READY driver ').split()[-1]
        sim = start([sys.executable, root/'sourceCode/simulators/ecu_simulator.py', '--port', 0,
                     '--trace', artifacts/'can-frames.jsonl'], 'READY ecu-simulator ').split()[-1]
        start([executables[1], port], 'READY tcu.mcu ', 'mcu',
              {'TCU_MCU_TRANSPORT': 'simcan', 'TCU_SIMCAN_PORT': sim})
        start([executables[2], port], 'READY tcu.remotediag ', 'remote')
        if with_local:
            start([executables[5], port], 'READY tcu.diagnostic ', 'diag',
                  {'TCU_DIAG_STATE_DIR': str(artifacts/'diagnostic-state')})
        start([executables[3], port], 'READY tcu.ada ', 'ada')
        results = []
        for uds in args.uds or ['22F190']:
            request = {'api_major': 1, 'operation': 'Execute', 'request_id': str(uuid.uuid4()),
                       'addressing': 'FUNCTIONAL' if args.functional else 'PHYSICAL',
                       'target': args.target, 'uds_hex': uds,
                       'call_deadline_mono_ns': str(time.monotonic_ns()+args.deadline_ms*1_000_000)}
            reply = subprocess.run([str(executables[4]), port, 'tcu.ada', '0x1101'],
                                   input=json.dumps(request), text=True, capture_output=True,
                                   env=environment('tester'), cwd=artifacts, timeout=20)
            if reply.returncode:
                raise RuntimeError(f'client transport failed: {reply.stderr.strip()}')
            results.append(json.loads(reply.stdout))
        print(json.dumps(results[0] if len(results)==1 else results, indent=2))
        return 0 if all(result.get('error') == 'OK' for result in results) else 2
    finally:
        for proc in reversed(processes):
            if proc.poll() is None:
                proc.send_signal(signal.SIGTERM)
                try:
                    proc.wait(timeout=6)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=3)
            for owner, reader in readers:
                if owner is proc:
                    reader.join(timeout=1)
            if proc.stdout:
                proc.stdout.close()
        print(f'Artifacts: {artifacts}', file=sys.stderr)


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (RuntimeError, subprocess.TimeoutExpired) as error:
        print(f'Diagnostic V1: {error}', file=sys.stderr)
        sys.exit(1)
