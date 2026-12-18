#!/usr/bin/env python3
"""Three independent ECU peers using Linux CAN_ISOTP and raw functional SF RX.

Requires existing UP vcan0/vcan1. Never creates or configures host interfaces.
No UDP adapter or synthesized MCU API responses are used by this simulator.
"""
import argparse
import json
from pathlib import Path
import signal
import socket
import struct
import threading
import time

SOL_CAN_ISOTP = 106
CAN_ISOTP_OPTS, CAN_ISOTP_RECV_FC, CAN_ISOTP_LL_OPTS = 1, 2, 5
TARGETS = [('vcan0', 1, 0x7e0, 0x7e8), ('vcan0', 2, 0x7e1, 0x7e9), ('vcan1', 257, 0x7e0, 0x7e8)]
FRAME = struct.Struct('=IB3x8s')


class KernelSimulator:
    def __init__(self, trace=None):
        self.stop = threading.Event()
        self.sockets = []
        self.peers = []
        self.threads = []
        self.lock = threading.Lock()
        self.trace = trace

    def listen(self, function, *args):
        worker = threading.Thread(target=function, args=args, daemon=True)
        self.threads.append(worker)
        worker.start()

    def configure(self, sock):
        for option in (socket.SO_RCVBUF, socket.SO_SNDBUF):
            sock.setsockopt(socket.SOL_SOCKET, option, 16384)
        sock.settimeout(.1)
        self.sockets.append(sock)

    def response(self, responder, request):
        if request == bytes.fromhex('22F190'):
            return bytes.fromhex('62F190')+f'TCUDEMO{responder:010d}'.encode()
        if request == bytes.fromhex('22F1A0'):
            return bytes.fromhex('62F1A0')+bytes(n & 255 for n in range(4092))
        if request == bytes.fromhex('1901FF'):
            return bytes.fromhex('590109010003')
        return bytes([0x7f, request[0] if request else 0, 0x11])

    def send(self, peer, request):
        with peer['lock']:
            peer['socket'].send(self.response(peer['responder'], request), socket.MSG_DONTWAIT)

    def physical(self, peer):
        while not self.stop.is_set():
            try:
                request = peer['socket'].recv(4096)
                if request:
                    self.send(peer, request)
            except socket.timeout:
                continue
            except OSError:
                if self.stop.is_set():
                    return
                raise

    def functional(self, interface, raw):
        while not self.stop.is_set():
            try:
                packet = raw.recv(FRAME.size)
            except socket.timeout:
                continue
            except OSError:
                if self.stop.is_set():
                    return
                raise
            can_id, length, data = FRAME.unpack(packet)
            if can_id != 0x7df or length != 8 or data[0] >> 4 != 0 or not 1 <= data[0] <= 7:
                continue
            for peer in self.peers:
                if peer['interface'] == interface:
                    self.send(peer, data[1:1+data[0]])

    def monitor(self, interface, raw):
        while not self.stop.is_set():
            try:
                packet = raw.recv(FRAME.size)
            except socket.timeout:
                continue
            except OSError:
                if self.stop.is_set():
                    return
                raise
            if len(packet) != FRAME.size:
                continue
            can_id, length, data = FRAME.unpack(packet)
            with self.lock:
                if self.trace:
                    with self.trace.open('a') as stream:
                        stream.write(json.dumps({'mono_ns': time.monotonic_ns(), 'interface': interface,
                                                 'can_id': f'{can_id:03X}', 'dlc': length,
                                                 'data': data.hex().upper()})+'\n')

    def start(self):
        for interface, responder, request_id, response_id in TARGETS:
            sock = socket.socket(socket.AF_CAN, socket.SOCK_DGRAM, socket.CAN_ISOTP)
            self.configure(sock)
            sock.setsockopt(SOL_CAN_ISOTP, CAN_ISOTP_OPTS, struct.pack('=IIBBBB', 4, 0, 0, 0, 0, 0))
            sock.setsockopt(SOL_CAN_ISOTP, CAN_ISOTP_RECV_FC, bytes([8, 5, 0]))
            sock.setsockopt(SOL_CAN_ISOTP, CAN_ISOTP_LL_OPTS, bytes([16, 8, 0]))
            sock.bind((interface, request_id, response_id))
            self.peers.append({'interface': interface, 'responder': responder, 'socket': sock,
                               'lock': threading.Lock()})
        for peer in self.peers:
            self.listen(self.physical, peer)
        for interface in ('vcan0', 'vcan1'):
            sock = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
            self.configure(sock)
            sock.setsockopt(socket.SOL_CAN_RAW, socket.CAN_RAW_FILTER, struct.pack('=II', 0x7df, 0xc00007ff))
            sock.bind((interface,))
            self.listen(self.functional, interface, sock)
            monitor = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
            self.configure(monitor)
            monitor.bind((interface,))
            self.listen(self.monitor, interface, monitor)

    def close(self):
        self.stop.set()
        for sock in self.sockets:
            sock.close()
        for thread in self.threads:
            thread.join(timeout=1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--trace', type=Path)
    args = parser.parse_args()
    simulator = KernelSimulator(args.trace)
    try:
        simulator.start()
        signal.signal(signal.SIGTERM, lambda *_: simulator.stop.set())
        signal.signal(signal.SIGINT, lambda *_: simulator.stop.set())
        print('READY kernel-ecu-simulator vcan0 vcan1', flush=True)
        simulator.stop.wait()
        return 0
    except OSError as error:
        print(f'BLOCKED kernel ECU peers: errno={error.errno} {error.strerror}', flush=True)
        return 77
    finally:
        simulator.close()


if __name__ == '__main__':
    raise SystemExit(main())
