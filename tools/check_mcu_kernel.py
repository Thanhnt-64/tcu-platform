#!/usr/bin/env python3
"""On-host acceptance for the real MCU Linux SocketCAN/ISO-TP backend.

Requires existing UP vcan0/vcan1 and bounded kernel ISO-TP allocation. Performs
no privileged setup or host mutation. Exit77 means capability BLOCKED, not PASS.
"""
import argparse
import json
import os
from pathlib import Path
import queue
import signal
import socket
import subprocess
import sys
import threading
import time


def probe():
    observations = []
    for kind, protocol in [(socket.SOCK_RAW, socket.CAN_RAW), (socket.SOCK_DGRAM, socket.CAN_ISOTP)]:
        try:
            endpoint = socket.socket(socket.AF_CAN, kind, protocol)
            endpoint.close()
            observations.append({'capability': f'AF_CAN protocol{protocol}', 'supported': True})
        except OSError as error:
            observations.append({'capability': f'AF_CAN protocol{protocol}', 'supported': False,
                                 'errno': error.errno, 'detail': error.strerror})
    for interface in ('vcan0', 'vcan1'):
        try:
            socket.if_nametoindex(interface)
            observations.append({'capability': interface, 'supported': True})
        except OSError as error:
            observations.append({'capability': interface, 'supported': False, 'detail': str(error)})
    try:
        allocation = int(Path('/sys/module/can_isotp/parameters/max_pdu_size').read_text())
        observations.append({'capability': 'kernel_pdu_allocation', 'supported': 4095 <= allocation <= 32768,
                             'value': allocation})
    except (OSError, ValueError) as error:
        observations.append({'capability': 'kernel_pdu_allocation', 'supported': False, 'detail': str(error)})
    return observations


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=Path('build/diagnostic/bin'))
    parser.add_argument('--report', type=Path)
    parser.add_argument('--probe-only', action='store_true')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    build = args.build_dir.resolve()
    build.mkdir(parents=True, exist_ok=True)
    report = args.report or build/'kernel-host-report.json'
    report.parent.mkdir(parents=True, exist_ok=True)
    results = {'profile': 'MCU-SIM-1', 'backend': 'Linux CAN_ISOTP + raw functional SF/local echo',
               'probes': probe(), 'status': 'NOT_RUN', 'cases': []}

    def save():
        report.write_text(json.dumps(results, indent=2)+'\n')

    if not all(item['supported'] for item in results['probes']):
        results['status'] = 'BLOCKED'
        results['detail'] = 'Required host capability unavailable; no kernel transport acceptance executed'
        save()
        print(f'BLOCKED kernel acceptance; evidence {report}')
        return 77
    if args.probe_only:
        results['status'] = 'NOT_RUN'
        results['detail'] = 'Capability probe only; options/readback/wire/timeout acceptance not executed'
        save()
        print(f'INFO kernel probes passed; acceptance NOT_RUN; evidence {report}')
        return 0
    sources = [root/'sourceCode/services/mcu/tests/kernel_transport_host_test.cpp',
               root/'sourceCode/services/mcu/service/src/KernelCanTransport.cpp',
               root/'sourceCode/services/mcu/service/src/CanTransport.cpp']
    binary = build/'kernel-transport-host-test'
    if not binary.exists() or any(source.stat().st_mtime > binary.stat().st_mtime for source in sources):
        try:
            subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                            '-pthread', '-I'+str(root/'sourceCode/services/mcu/service/include'),
                            *map(str, sources), '-o', str(binary)], check=True, timeout=90)
        except (OSError, subprocess.SubprocessError) as error:
            results['status'] = 'FAIL'
            results['detail'] = f'Host test build failed: {error}'
            save()
            print(results['detail'], file=sys.stderr)
            return 1
    trace = build/f'kernel-frames-{time.monotonic_ns()}.jsonl'
    child = subprocess.Popen([sys.executable, str(root/'sourceCode/simulators/kernel_ecu_simulator.py'),
                              '--trace', str(trace)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lines = queue.Queue()

    def drain():
        for line in child.stdout:
            lines.put(line.rstrip())
        lines.put(None)

    reader = threading.Thread(target=drain, daemon=True)
    reader.start()
    try:
        ready = lines.get(timeout=10)
        if not ready or not ready.startswith('READY kernel-ecu-simulator'):
            raise RuntimeError(f'ECU simulator not ready: {ready}')
        check = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
        results['stdout'] = check.stdout
        results['stderr'] = check.stderr
        if check.returncode == 77:
            results['status'] = 'BLOCKED'
            results['detail'] = 'Kernel transport option/readback/bounded-allocation gate rejected this host'
            return 77
        if check.returncode:
            raise RuntimeError(f'Kernel transport acceptance exit{check.returncode}: {check.stderr.strip()}')
        results['cases'] = [{'status': 'PASS', 'detail': line[5:]} for line in check.stdout.splitlines()
                            if line.startswith('PASS ')]
        frames = [json.loads(line) for line in trace.read_text().splitlines()]
        long_cf = [item for item in frames if item['can_id']=='7E9' and bytes.fromhex(item['data'])[0] >> 4 == 2]
        flow = [item for item in frames if item['data'].startswith('300805')]
        functional = [item for item in frames if item['can_id']=='7DF' and item['data'].startswith('031901FF')]
        if len(long_cf) != 585 or len(flow) < 75 or {item['interface'] for item in functional} != {'vcan0','vcan1'}:
            raise RuntimeError('Wire monitor did not observe585longCF/BS8-STmin5msFC/two functional bus frames')
        if any(item['dlc'] != 8 for item in frames):
            raise RuntimeError('Observed frame outside selected Classic CAN DLC8 profile')
        results['wire'] = {'frames': len(frames), 'long_cf': len(long_cf), 'bs8_stmin5_fc': len(flow),
                           'functional_interfaces': sorted({item['interface'] for item in functional}),
                           'trace': str(trace)}
        results['status'] = 'PASS'
        results['detail'] = 'Selected physical/functional/4095byte/close scenarios only; not full kernel fault/soak proof'
        print(f'PASS real kernel transport acceptance; evidence {report}')
        return 0
    except (RuntimeError, OSError, subprocess.SubprocessError, queue.Empty) as error:
        results['status'] = 'FAIL'
        results['detail'] = str(error)
        print(f'FAIL {error}; evidence {report}', file=sys.stderr)
        return 1
    finally:
        if child.poll() is None:
            child.send_signal(signal.SIGTERM)
            try:
                child.wait(timeout=5)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait(timeout=3)
        reader.join(timeout=1)
        if child.stdout:
            child.stdout.close()
        save()


if __name__ == '__main__':
    raise SystemExit(main())
