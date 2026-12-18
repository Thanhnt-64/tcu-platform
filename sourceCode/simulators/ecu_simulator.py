#!/usr/bin/env python3
"""Separate UDS ECU peers on an explicit userspace Classic-CAN frame bus.

TCF1 datagrams carry one actual 8-byte SF/FF/CF/FC frame. This adapter does not
claim Linux CAN_ISOTP or physical CAN TX confirmation. Receipt ACK is simulator
transport evidence only. Loopback UDP ports need no privileged host mutation.
"""
import argparse
import json
import socket
import struct
import threading
import time
from pathlib import Path

FRAME = struct.Struct('!4sBBHIB3x8s')
TARGETS = {(1, 0x7e0): (1, 0x7e8), (1, 0x7e1): (2, 0x7e9), (2, 0x7e0): (257, 0x7e8)}


class Simulator:
    def __init__(self, port, trace, fault):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(('127.0.0.1', port))
        self.sock.settimeout(.1)
        self.lock = threading.Lock()
        self.rx = {}
        self.flow = {}
        self.sequence = 1
        self.trace = trace
        self.fault = fault
        self.sessions = {}

    def record(self, direction, bus, can_id, data):
        if self.trace:
            with self.trace.open('a') as stream:
                stream.write(json.dumps({'mono_ns': time.monotonic_ns(), 'direction': direction,
                                         'bus': bus, 'can_id': f'{can_id:03X}', 'data': data.hex().upper()}) + '\n')

    def send(self, addr, bus, can_id, data):
        with self.lock:
            sequence = self.sequence
            self.sequence += 1
            self.sock.sendto(FRAME.pack(b'TCF1', 1, bus, can_id, sequence, 8, data), addr)
            self.record('ECU_TX', bus, can_id, data)

    def tx_pdu(self, addr, bus, req, resp, data):
        if self.fault == 'silence':
            return
        if self.fault == 'delay':
            time.sleep(1)
        if len(data) <= 7:
            self.send(addr, bus, resp, bytes([len(data)]) + data + bytes(7-len(data)))
            return
        event = threading.Event()
        key = (addr, bus, req)
        with self.lock:
            self.flow[key] = (event, [0, 8, 5])
        self.send(addr, bus, resp, bytes([0x10 | (len(data)>>8), len(data)&255]) + data[:6])
        offset, sequence, block = 6, 1, 0
        if not event.wait(1):
            return
        event.clear()
        while offset < len(data):
            with self.lock:
                active = self.flow.get(key)
            if not active:
                return
            event, fc = active
            if fc[0] != 0:
                return
            time.sleep(fc[2] / 1000 if fc[2] <= 0x7f else .0001 * (fc[2]-0xf0))
            if self.fault == 'drop_cf' and block == 1:
                return
            payload = data[offset:offset+7]
            emitted = (sequence + 1) & 15 if self.fault == 'wrong_sequence' and offset == 6 else sequence
            self.send(addr, bus, resp, bytes([0x20 | emitted]) + payload + bytes(7-len(payload)))
            offset += len(payload)
            sequence = (sequence + 1) & 15
            block += 1
            if offset < len(data) and fc[1] and block == fc[1]:
                block = 0
                if not event.wait(1):
                    return
                event.clear()
        with self.lock:
            self.flow.pop(key, None)

    def respond(self, addr, bus, request_id, uds):
        responder, response_id = TARGETS[(bus, request_id)]
        sid = uds[0] if uds else 0
        if uds == b'\x10\x03':
            self.sessions[(bus, responder)] = 3
            response = b'\x50\x03\x00\x32\x01\xf4'
        elif uds == b'\x10\x01':
            self.sessions[(bus, responder)] = 1
            response = b'\x50\x01\x00\x32\x01\xf4'
        elif sid == 0x3e:
            if len(uds) == 2 and uds[1] & 0x80:
                return
            response = b'\x7e\x00'
        elif uds == b'\x22\xf1\x90':
            vin = f'TCUDEMO{responder:010d}'.encode()
            response = b'\x62\xf1\x90' + vin
        elif sid == 0x22 and len(uds) == 3 and uds[1:] in (b'\xf1\xa0', b'\xf1\xa2', b'\xf2\x00'):
            response = b'\x62' + uds[1:] + bytes((i & 255 for i in range(4092)))
        elif uds == b'\x22\xf1\xa1':
            response = b'\x62\xf1\xa1' + f'TCUDEMO{responder:010d}'.encode()
        elif sid == 0x11:
            response = bytes([0x51, uds[1] if len(uds)>1 else 1])
        elif sid == 0x22:
            response = bytes([0x7f, sid, 0x31])
        elif sid == 0x19 and len(uds) >= 2:
            if uds[1] == 1:
                response = bytes.fromhex('590109010003')
            elif uds[1] == 2:
                response = bytes.fromhex('590209012345090ABCDE0923456709')
            elif uds[1] == 3:
                response = bytes.fromhex('5903012345010ABCDE02')
            else:
                response = bytes([0x7f, sid, 0x12])
        else:
            response = bytes([0x7f, sid, 0x11])
        if self.fault == 'nrc':
            response = bytes([0x7f, sid, 0x31])
        if (self.fault == 'pending' and sid == 0x22) or uds == b'\x22\xf1\xa1':
            self.tx_pdu(addr, bus, request_id, response_id, bytes([0x7f, sid, 0x78]))
            time.sleep(.08)
        if self.fault == 'wrong_did' and sid == 0x22 and len(response)>3:
            response = response[:2] + bytes([response[2]^1]) + response[3:]
        self.tx_pdu(addr, bus, request_id, response_id, response)

    def deliver(self, addr, bus, can_id, uds):
        targets = [key for key in TARGETS if key[0] == bus] if can_id == 0x7df else [(bus, can_id)]
        for selected in targets:
            if selected in TARGETS:
                thread = threading.Thread(target=self.respond, args=(addr, bus, selected[1], uds), daemon=True)
                thread.start()

    def receive(self, addr, bus, can_id, data):
        key = (addr, bus, can_id)
        kind = data[0] >> 4
        if kind == 3:
            with self.lock:
                flow = self.flow.get(key)
                if flow:
                    flow[1][:] = [data[0]&15, data[1], data[2]]
                    flow[0].set()
            return
        if kind == 0:
            length = data[0] & 15
            if 1 <= length <= 7:
                self.deliver(addr, bus, can_id, data[1:1+length])
        elif kind == 1 and (bus, can_id) in TARGETS:
            total = ((data[0]&15)<<8) | data[1]
            if 8 <= total <= 4095:
                self.rx[key] = [bytearray(data[2:]), total, 1, 0]
                self.send(addr, bus, TARGETS[(bus, can_id)][1], bytes([0x30, 8, 5, 0, 0, 0, 0, 0]))
        elif kind == 2 and key in self.rx:
            rx = self.rx[key]
            if data[0]&15 != rx[2]:
                self.rx.pop(key)
                return
            rx[0].extend(data[1:1+min(7,rx[1]-len(rx[0]))])
            rx[2] = (rx[2]+1)&15
            rx[3] += 1
            if len(rx[0]) == rx[1]:
                self.rx.pop(key)
                self.deliver(addr,bus,can_id,bytes(rx[0]))
            elif rx[3] == 8:
                rx[3] = 0
                self.send(addr,bus,TARGETS[(bus,can_id)][1],bytes([0x30,8,5,0,0,0,0,0]))

    def run(self):
        print(f'READY ecu-simulator {self.sock.getsockname()[1]}', flush=True)
        while True:
            try:
                packet, addr = self.sock.recvfrom(1024)
            except socket.timeout:
                continue
            if len(packet) != FRAME.size:
                continue
            magic, kind, bus, can_id, sequence, dlc, data = FRAME.unpack(packet)
            if magic != b'TCF1' or kind not in (1,3) or dlc != 8:
                continue
            self.sock.sendto(FRAME.pack(magic,2,bus,can_id,sequence,8,data),addr)
            if kind == 1:
                self.record('MCU_TX',bus,can_id,data)
                self.receive(addr,bus,can_id,data)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--port',type=int,default=19001)
    parser.add_argument('--trace',type=Path)
    parser.add_argument('--fault',choices=['none','silence','delay','nrc','pending','wrong_did','wrong_sequence','drop_cf'],default='none')
    args=parser.parse_args()
    Simulator(args.port,args.trace,args.fault).run()

if __name__=='__main__':
    main()
