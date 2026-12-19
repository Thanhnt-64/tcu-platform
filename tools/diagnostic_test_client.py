#!/usr/bin/env python3
"""Test-only native Binder client and JSON stdin/stdout fixture facade.

The wire contains native 44-byte Binder frames and bounded internal-profile DTOs.
This deliberately independent test client is not a production RPC helper.
"""
import json
import os
import socket
import struct
import sys
import time
import uuid
import queue
import threading
from diagnostic_payload import Writer, Reader, encode_request, decode_reply

HEADER = struct.Struct('!2sBBIQQIIQI')
assert HEADER.size == 44


def require(condition, message):
    if not condition:
        raise AssertionError(message)


class NativeStatusError(AssertionError):
    """An actual native error frame, distinct from malformed DTO failures."""
    def __init__(self, kind, status):
        self.kind, self.status = kind, status
        super().__init__(f'raw Binder native status={status}')


class RawClient:
    def __init__(self, port, actor):
        self.actor = actor
        self.socket = socket.create_connection(('127.0.0.1', port), timeout=60)
        self.socket.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.request, self.endpoint, self.services = 0, 0, {}
        self.calls = {}
        self._send_lock = threading.Lock()
        self._pending = {}
        self._closed = False
        self.socket.settimeout(None)
        self._receiver = threading.Thread(target=self._receive, daemon=True)
        self._receiver.start()
        name = ('diagnostic-test-' + str(uuid.uuid4())).encode()
        reply = self.native(0, 0, 1, struct.pack('!IH', 0x1f10, len(name)) + name)
        require(reply['type'] == 2 and reply['status'] == 0 and len(reply['payload']) == 12,
                'native registration failed')
        self.endpoint, _ = struct.unpack('!QI', reply['payload'])

    def close(self):
        self._closed = True
        try:
            self.socket.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.socket.close()
        self._receiver.join(timeout=2)


    def receive_exact(self, count):
        data = bytearray()
        while len(data) < count:
            chunk = self.socket.recv(count - len(data))
            if not chunk:
                raise ConnectionError('native peer disconnected')
            data.extend(chunk)
        return bytes(data)

    def _receive(self):
        try:
            while not self._closed:
                magic, version, kind, size, source, destination, api, op, request, status = HEADER.unpack(self.receive_exact(44))
                require(magic == b'\xff\xfe' and version == 1 and size <= 1048532, 'malformed native response')
                data = self.receive_exact(size)
                if kind == 3:
                    continue
                with self._send_lock:
                    pending = self._pending.pop(request, None)
                if pending:
                    output, expected_api, expected_op = pending
                    if api != expected_api or op != expected_op:
                        output.put(AssertionError('native correlation mismatch'))
                    else:
                        output.put(dict(type=kind, status=status, source=source, destination=destination, payload=data))
        except Exception as error:
            with self._send_lock:
                pending, self._pending = self._pending, {}
            for output, _, _ in pending.values():
                output.put(error)

    def native(self, endpoint, service, operation, payload):
        output = queue.Queue(maxsize=1)
        with self._send_lock:
            require(not self._closed, 'native client closed')
            self.request += 1
            request = self.request
            self._pending[request] = output, service, operation
            self.socket.sendall(HEADER.pack(b'\xff\xfe', 1, 1, len(payload), self.endpoint,
                endpoint, service, operation, request, 0) + payload)
        try:
            result = output.get(timeout=65)
        except queue.Empty:
            raise TimeoutError('native test call did not complete')
        if isinstance(result, Exception):
            raise result
        return result

    def resolve(self, name, api):
        if name not in self.services:
            data = name.encode()
            answer = self.native(0, 0, 2, struct.pack('!H', len(data)) + data)
            require(answer['type'] == 2 and answer['status'] == 0 and len(answer['payload']) == 12,
                    'native resolve failed')
            endpoint, found = struct.unpack('!QI', answer['payload'])
            require(found == api, 'wrong resolved API')
            self.services[name] = endpoint
        return self.services[name]

    def envelope(self, name, api, args, timeout_ms=5000):
        self.services.pop(name, None)  # Re-resolve after provider restart, retaining caller session.
        endpoint = self.resolve(name, api)
        if name == 'tcu.mcu':
            args = dict(args)
            if not args.pop('_preserve_caller_for_test', False):
                args['caller_instance_id'] = 'endpoint-'+str(self.endpoint)
        operation, body = encode_request(name, args)
        return self.prepare_payload(name, api, operation, body, timeout_ms, args.get('operation', 'Execute'))

    def prepare_payload(self, name, api, operation, body, timeout_ms=5000, operation_name='Execute'):
        endpoint = self.resolve(name, api)
        require(0 < timeout_ms <= 60000, 'invalid test timeout')
        payload = b'\x00\x02' + body
        self.calls[payload] = (name, operation_name, operation)
        return endpoint, payload

    def send_envelope(self, endpoint, api, payload, operation=None):
        if operation is None:
            operation = self.calls[payload][2]
        return self.native(endpoint, api, operation, payload)

    def decode_answer(self, request, answer):
        name, operation, _ = self.calls[request]
        if answer['status'] != 0:
            raise NativeStatusError(answer['type'], answer['status'])
        require(answer['type'] == 2, 'raw Binder unexpected response type')
        payload = answer['payload']
        require(payload[:2] == b'\x00\x02', 'native payload schema mismatch')
        return decode_reply(name, operation, payload[2:])

    def call(self, name, api, args, timeout_ms=5000):
        endpoint, payload = self.envelope(name, api, args, timeout_ms)
        return self.decode_answer(payload, self.send_envelope(endpoint, api, payload))


def main():
    if len(sys.argv) != 4:
        raise ValueError('test facade requires PORT SERVICE API_ID')
    actor = 'internal-client'
    request = json.load(sys.stdin)
    # Stats requests historically omitted their own deadline. Supply only that
    # DTO default; explicitly expired business deadlines must reach the service.
    if request.get('operation') == 'GetStats' and 'call_deadline_mono_ns' not in request:
        request['call_deadline_mono_ns'] = time.monotonic_ns() + 1500000000
    client = RawClient(int(sys.argv[1]), actor)
    try:
        result = client.call(sys.argv[2], int(sys.argv[3]), request,
                             int(os.environ.get('TCU_CALL_TIMEOUT_MS', '20000')))
        print(json.dumps(result, separators=(',', ':')))
    finally:
        client.close()


if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        print(f'diagnostic test facade: {type(error).__name__}: {error}', file=sys.stderr)
        sys.exit(1)
