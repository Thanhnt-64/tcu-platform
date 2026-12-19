#!/usr/bin/env python3
"""Bounded UDP echo/capture fixture; run only inside the test namespaces."""
import argparse
from collections import Counter
import json
from pathlib import Path
import selectors
import signal
import socket
import struct
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['echo', 'capture'])
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    running = True

    def stop(*_):
        nonlocal running
        running = False

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    selector = selectors.DefaultSelector()
    flows = Counter()
    first, last = {}, {}
    if args.mode == 'echo':
        for address, port in [('172.22.99.10', 37001), ('172.22.99.11', 37001),
                              ('172.22.99.12', 37002)]:
            endpoint = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            endpoint.bind((address, port))
            endpoint.setblocking(False)
            selector.register(endpoint, selectors.EVENT_READ)
    else:
        for interface in ('wifi-sim0', 'cell-sim0'):
            endpoint = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(0x0800))
            endpoint.bind((interface, 0))
            endpoint.setblocking(False)
            selector.register(endpoint, selectors.EVENT_READ, interface)
    print('READY network-'+args.mode, flush=True)
    try:
        while running:
            for key, _ in selector.select(.1):
                if args.mode == 'echo':
                    payload, source = key.fileobj.recvfrom(257)
                    if 0 < len(payload) <= 256:
                        key.fileobj.sendto(payload, source)
                else:
                    packet = key.fileobj.recv(2048)
                    if len(packet) < 42 or packet[12:14] != b'\x08\x00':
                        continue
                    ip = packet[14:]
                    size = (ip[0] & 15)*4
                    if ip[0] >> 4 != 4 or ip[9] != 17 or len(ip) < size+8:
                        continue
                    # Count only fixture traffic, never retain packets/payloads.
                    source, target = socket.inet_ntoa(ip[12:16]), socket.inet_ntoa(ip[16:20])
                    port = struct.unpack('!H', ip[size+2:size+4])[0]
                    if source not in ('172.22.10.2', '172.22.20.2') or target not in (
                            '172.22.99.10', '172.22.99.11', '172.22.99.12'):
                        continue
                    if port not in (37001, 37002):
                        continue
                    flow = (key.data, source, target, port)
                    flows[flow] = min(flows[flow]+1, 2**63-1)
                    now = time.monotonic_ns()
                    first.setdefault(flow, now)
                    last[flow] = now
    finally:
        for key in list(selector.get_map().values()):
            key.fileobj.close()
        selector.close()
        if args.report:
            args.report.write_text(json.dumps(dict(flows=[dict(interface=flow[0], source=flow[1],
                target=flow[2], port=flow[3], packets=count,
                first_mono_ns=first[flow], last_mono_ns=last[flow])
                for flow, count in sorted(flows.items())]), indent=2)+'\n')


if __name__ == '__main__':
    main()
