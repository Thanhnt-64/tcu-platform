#!/usr/bin/env python3
"""Actual isolated Linux route/probe/canary test. Missing capabilities => exit77.

No sudo, host route changes, NAT or externally reachable servers. Namespaces
must not exist before this run. Only resources created by this run are deleted.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
from check_core_services import Harness, require

ROOT = Path(__file__).resolve().parents[1]
CORE, WIFI, CELL, END = 'tcu-core', 'tcu-wifi-gw', 'tcu-cell-gw', 'tcu-endpoints'


def command(*args):
    return subprocess.run([str(x) for x in args], check=True, capture_output=True, text=True).stdout


class LinuxHarness(Harness):
    def start(self, label, program, actor=None, extra=None, ready=None):
        namespace = END if label == 'echo' else CORE
        return super().start(label, ['ip', 'netns', 'exec', namespace, *program], actor, extra, ready)

    def cli(self, mode='network-status', actor='reader', timeout=15):
        result = subprocess.run(['ip', 'netns', 'exec', CORE,
                                 str(self.build/'core-services-cli'), str(self.port), mode],
                                cwd=self.output, env=self.env(actor), capture_output=True,
                                text=True, timeout=timeout)
        require(result.returncode == 0, 'Native scoped client failed: '+result.stderr.strip())
        return result.stdout

    def status(self, mode='network-status'):
        return super().status(mode)

    def route(self, expected, seconds):
        def verify():
            status = self.status()
            return status if status['network.verified'] == expected and status['network.available'] == '1' else None
        return self.eventually(verify, seconds)

    def run_linux(self):
        capture = self.start('capture', [sys.executable, ROOT/'tools/network_fixture.py',
                                       'capture', '--report', self.output/'capture.json'],
                             ready='READY network-capture')
        self.start('echo', [sys.executable, ROOT/'tools/network_fixture.py', 'echo'], ready='READY network-echo')
        driver = self.start('driver', [self.build/'driver', 0], ready='READY driver ')
        self.port = driver['ready_line'].split()[-1]
        network = self.start('network', [self.build/'connectivity-service', self.port], 'network',
                             {'TCU_NETWORK_BACKEND': 'linux', 'TCU_NETWORK_NAMESPACE': '/run/netns/tcu-core'},
                             'READY tcu.connectivity ')
        self.start('gate', [self.build/'core-services-cli', self.port, 'network-fixture'],
                   'fixture', ready='READY network-fixture')
        protected = command('ip', '-n', CORE, '-j', 'route', 'show', '172.22.30.0/30')
        rules = command('ip', '-n', CORE, '-j', 'rule', 'show')

        def wifi():
            status = self.route('2', 5)
            require(status['network.interface'] == 'wifi-sim0' and status['network.source'] == '172.22.10.2',
                    'WiFi egress/source mismatch')
            return 'owned route + kernel FIB lookup + actual unbound UDP echo on WiFi'
        self.case('CORE-LINUX-01', wifi)

        def fallback():
            command('ip', '-n', CORE, 'link', 'set', 'wifi-sim0', 'down')
            status = self.route('3', 5)
            require(status['network.interface'] == 'cell-sim0' and status['network.source'] == '172.22.20.2',
                    'Cellular egress/source mismatch')
            return 'actual Linux link loss and owned route switches to cellular, fresh unbound canary succeeds'
        self.case('CORE-LINUX-02', fallback)

        def recovery():
            command('ip', '-n', CORE, 'link', 'set', 'wifi-sim0', 'up')
            started = time.monotonic()
            while time.monotonic()-started < 29:
                require(self.status()['network.verified'] == '3', 'Preferred recovery happened before30s stability')
                time.sleep(.25)
            self.route('2', 8)
            return 'actual30s preferred-path stability window, then route/canary returns to WiFi'
        self.case('CORE-LINUX-03', recovery)

        def protection():
            require(command('ip', '-n', CORE, '-j', 'route', 'show', '172.22.30.0/30') == protected,
                    'Protected vehicle route changed')
            require(command('ip', '-n', CORE, '-j', 'rule', 'show') == rules, 'Source rules changed')
            self.stop(capture)
            flows = json.loads((self.output/'capture.json').read_text())['flows']
            for interface, source in [('wifi-sim0', '172.22.10.2'), ('cell-sim0', '172.22.20.2')]:
                require(any(row['interface'] == interface and row['source'] == source and
                            row['target'] == '172.22.99.12' and row['port'] == 37002 and row['packets'] > 0
                            for row in flows), 'No actual unbound canary egress capture on '+interface)
            elapsed, code = self.stop(network)
            require(code == 0, 'Network stop failed')
            return f'captured actual WiFi/cellular canary packets; protected route/rules unchanged; stop {elapsed:.1f}ms'
        self.case('CORE-LINUX-04', protection)


def provision(created):
    for name in (CORE, WIFI, CELL, END):
        command('ip', 'netns', 'add', name)
        created.append(name)
        command('ip', '-n', name, 'link', 'set', 'lo', 'up')
        for setting in ('net.ipv4.conf.all.rp_filter=0', 'net.ipv4.conf.default.rp_filter=0'):
            command('ip', 'netns', 'exec', name, 'sysctl', '-q', '-w', setting)

    def pair(ns1, dev1, address1, ns2, dev2, address2):
        command('ip', '-n', ns1, 'link', 'add', dev1, 'type', 'veth', 'peer', 'name', dev2, 'netns', ns2)
        for ns, dev, address in ((ns1, dev1, address1), (ns2, dev2, address2)):
            command('ip', '-n', ns, 'addr', 'add', address, 'dev', dev)
            command('ip', '-n', ns, 'link', 'set', dev, 'up')
    pair(CORE, 'wifi-sim0', '172.22.10.2/30', WIFI, 'tcu-wifi0', '172.22.10.1/30')
    pair(CORE, 'cell-sim0', '172.22.20.2/30', CELL, 'tcu-cell0', '172.22.20.1/30')
    pair(WIFI, 'wifi-ext0', '172.22.40.1/30', END, 'wifi-gw0', '172.22.40.2/30')
    pair(CELL, 'cell-ext0', '172.22.50.1/30', END, 'cell-gw0', '172.22.50.2/30')
    pair(CORE, 'vehicle0', '172.22.30.2/30', END, 'vehicle-peer0', '172.22.30.1/30')
    for suffix in (10, 11, 12):
        command('ip', '-n', END, 'addr', 'add', f'172.22.99.{suffix}/32', 'dev', 'lo')
    for ns, dev, gateway in ((WIFI, 'wifi-ext0', '172.22.40.2'), (CELL, 'cell-ext0', '172.22.50.2')):
        command('ip', 'netns', 'exec', ns, 'sysctl', '-q', '-w', 'net.ipv4.ip_forward=1')
        command('ip', '-n', ns, 'route', 'add', '172.22.99.0/24', 'via', gateway, 'dev', dev)
    for prefix, gateway, dev in (('172.22.10.0/30', '172.22.40.1', 'wifi-gw0'),
                                 ('172.22.20.0/30', '172.22.50.1', 'cell-gw0')):
        command('ip', '-n', END, 'route', 'add', prefix, 'via', gateway, 'dev', dev)
    for table, prefix, source, gateway, dev in (
            ('101', '172.22.10.0/30', '172.22.10.2', '172.22.10.1', 'wifi-sim0'),
            ('102', '172.22.20.0/30', '172.22.20.2', '172.22.20.1', 'cell-sim0')):
        command('ip', '-n', CORE, 'route', 'add', 'table', table, prefix, 'dev', dev, 'src', source)
        command('ip', '-n', CORE, 'route', 'add', 'table', table, 'default', 'via', gateway, 'dev', dev, 'src', source)
        command('ip', '-n', CORE, 'rule', 'add', 'priority', table, 'from', source+'/32', 'lookup', table)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=ROOT/'build/diagnostic/bin')
    parser.add_argument('--report', type=Path, default=ROOT/'build/core-services/linux-report.json')
    parser.add_argument('--keep-artifacts', type=Path)
    args = parser.parse_args()
    report = dict(profile='NET-SIM-1 scoped Linux', status='BLOCKED', tests=[],
                  review='main-authored/self-review; not independent or target acceptance')
    created, harness = [], None
    before = Path('/proc/net/route').read_bytes()
    code = 77
    try:
        effective = next(line.split()[1] for line in Path('/proc/self/status').read_text().splitlines()
                         if line.startswith('CapEff:'))
        required = (1 << 12) | (1 << 13) | (1 << 21)  # NET_ADMIN, NET_RAW, SYS_ADMIN for netns harness
        if not shutil.which('ip') or not shutil.which('sysctl') or int(effective, 16) & required != required:
            report['reason'] = 'CAP_NET_ADMIN/NET_RAW/SYS_ADMIN or iproute2/sysctl unavailable; no namespace mutations attempted'
        else:
            existing = command('ip', 'netns', 'list').splitlines()
            require(not any(line.split()[0] in (CORE, WIFI, CELL, END) for line in existing),
                    'Fixture namespace already exists; refusing reuse/deletion')
            folder = args.keep_artifacts or Path(tempfile.mkdtemp(prefix='network-fixture-', dir=ROOT/'build'))
            folder.mkdir(parents=True, exist_ok=True)
            provision(created)
            harness = LinuxHarness(args.build_dir, folder.resolve())
            harness.run_linux()
            report.update(status='PASS', tests=harness.results)
            code = 0
    except Exception as error:
        code = 1
        report.update(status='FAIL', reason=str(error), tests=harness.results if harness else [])
    finally:
        if harness:
            harness.cleanup()
        for namespace in reversed(created):
            try:
                command('ip', 'netns', 'delete', namespace)
            except subprocess.CalledProcessError:
                code = 1
                report.update(status='FAIL', reason='Fixture namespace cleanup failed: '+namespace)
        report['host_route_unchanged'] = Path('/proc/net/route').read_bytes() == before
        if not report['host_route_unchanged']:
            report.update(status='FAIL', reason='Host route changed during test')
            code = 1
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+'\n')
        print(report['status'], report.get('reason', 'actual Linux fixture completed'), flush=True)
        print('Report:', args.report)
    return code


if __name__ == '__main__':
    sys.exit(main())
