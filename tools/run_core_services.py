#!/usr/bin/env python3
"""Interactive native three-service demo with ephemeral test identities."""
import argparse
from pathlib import Path
import tempfile
from check_core_services import Harness, ROOT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=ROOT/'build/diagnostic/bin')
    args = parser.parse_args()
    (ROOT/'build').mkdir(exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix='core-demo-', dir=ROOT/'build'))
    harness = Harness(args.build_dir, folder)
    try:
        driver = harness.start('driver', [harness.build/'driver', 0], ready='READY driver ')
        harness.port = driver['ready_line'].split()[-1]
        harness.start('power', [harness.build/'power-service', harness.port], 'power', ready='READY tcu.power ')
        harness.start('network', [harness.build/'connectivity-service', harness.port], 'network',
                      {'TCU_NETWORK_BACKEND': 'fixture'}, 'READY tcu.connectivity ')
        harness.start('vehicle', [harness.build/'vehicle-data-service', harness.port], 'vehicle', ready='READY tcu.vehicle ')
        harness.start('fixture', [harness.build/'core-services-cli', harness.port, 'fixture'],
                      'fixture', ready='READY core-fixture')
        print('Native core demo ready. Policy fixture mode; no Linux route changes.')
        print('Commands: status | wifi-down | wifi-up | hold-test | quit')
        print('Logs:', folder, '(credentials/tokens are not printed)')
        while True:
            try:
                mode = input('core> ').strip()
            except EOFError:
                break
            if mode in ('quit', 'exit'):
                break
            if mode == 'status':
                print(harness.cli(mode), end='')
            elif mode in ('wifi-down', 'wifi-up'):
                print(harness.cli(mode, 'fixture'), end='')
            elif mode == 'hold-test':
                print(harness.cli('test-owner', 'owner'), end='')
            elif mode:
                print('Expected status, wifi-down, wifi-up, hold-test or quit')
    except KeyboardInterrupt:
        pass
    finally:
        harness.cleanup()


if __name__ == '__main__':
    main()
