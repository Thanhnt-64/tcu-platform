#!/usr/bin/env python3
"""Test-only native Binder client and JSON stdin/stdout fixture facade.

The wire contains native 44-byte Binder frames and authenticated bounded DTOs.
This deliberately independent test client is not a production RPC helper.
"""
import hashlib
import hmac
import json
import os
import socket
import struct
import sys
import time
import uuid
from diagnostic_payload import Writer, Reader, encode_request, decode_reply

HEADER = struct.Struct('!2sBBIQQIIQI')
assert HEADER.size == 44


def require(condition, message):
    if not condition:
        raise AssertionError(message)


class NativeStatusError(AssertionError):
    """An actual native error frame, distinct from malformed DTO/proof failures."""
    def __init__(self, kind, status):
        self.kind, self.status = kind, status
        super().__init__(f'raw Binder native status={status}')


class RawClient:
    def __init__(self, port, actor, registry):
        self.actor, self.credential = actor, registry[actor]
        self.socket = socket.create_connection(('127.0.0.1', port), timeout=60)
        self.socket.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.request, self.endpoint, self.services = 0, 0, {}
        self.calls = {}
        name = ('diagnostic-test-' + str(uuid.uuid4())).encode()
        reply = self.native(0, 0, 1, struct.pack('!IH', 0x1f10, len(name)) + name)
        require(reply['type'] == 2 and reply['status'] == 0 and len(reply['payload']) == 12,
                'native registration failed')
        self.endpoint, _ = struct.unpack('!QI', reply['payload'])

    def close(self):
        self.socket.close()

    def receive_exact(self, count):
        data = bytearray()
        while len(data) < count:
            chunk = self.socket.recv(count - len(data))
            if not chunk:
                raise ConnectionError('native peer disconnected')
            data.extend(chunk)
        return bytes(data)

    def native(self, endpoint, service, operation, payload):
        self.request += 1
        self.socket.sendall(HEADER.pack(b'\xff\xfe', 1, 1, len(payload), self.endpoint,
                                       endpoint, service, operation, self.request, 0) + payload)
        while True:
            magic, version, kind, size, source, destination, api, op, request, status = HEADER.unpack(self.receive_exact(44))
            require(magic == b'\xff\xfe' and version == 1 and size <= 1048532,
                    'malformed native response')
            data = self.receive_exact(size)
            if kind == 3:
                continue
            require(request == self.request and api == service and op == operation,
                    'native correlation mismatch')
            return {'type': kind, 'status': status, 'source': source,
                    'destination': destination, 'payload': data}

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
        endpoint = self.resolve(name, api)
        operation, body = encode_request(name, args)
        return self.sign_payload(name, api, operation, body, timeout_ms, args.get('operation', 'Execute'))

    def sign_payload(self, name, api, operation, body, timeout_ms=5000, operation_name='Execute'):
        endpoint = self.resolve(name, api)
        nonce = str(uuid.uuid4())
        expiry = time.monotonic_ns() + timeout_ms * 1000000
        require(0 < timeout_ms <= 60000, 'invalid test authentication expiry')
        out = Writer()
        out.number('H', 1); out.text(self.actor); out.number('Q', self.endpoint)
        out.number('Q', endpoint); out.number('I', api); out.text(name)
        out.number('I', operation); out.number('q', expiry); out.text(nonce, 36)
        out.blob(body, 64000)
        proof = hmac.new(bytes.fromhex(self.credential['key']), out.data, hashlib.sha256).digest()
        out.blob(proof, 32)
        payload = bytes(out.data)
        self.calls[payload] = (name, operation_name, operation, nonce, proof)
        return endpoint, payload

    def send_envelope(self, endpoint, api, payload, operation=None):
        if operation is None:
            operation = self.calls[payload][2]
        return self.native(endpoint, api, operation, payload)

    def decode_answer(self, request, answer):
        name, operation, _, nonce, request_proof = self.calls[request]
        if answer['status'] != 0:
            raise NativeStatusError(answer['type'], answer['status'])
        require(answer['type'] == 2, 'raw Binder unexpected response type')
        reader = Reader(answer['payload'])
        received_nonce, body, actual = reader.text(36), reader.blob(64000), reader.blob(32)
        reader.finish()
        require(received_nonce == nonce, 'response nonce mismatch')
        proof_input = Writer()
        proof_input.text('binder-response'); proof_input.blob(request_proof, 32)
        proof_input.blob(body, 64000)
        expected = hmac.new(bytes.fromhex(self.credential['key']), proof_input.data, hashlib.sha256).digest()
        require(hmac.compare_digest(actual, expected), 'response HMAC mismatch')
        return decode_reply(name, operation, body)

    def call(self, name, api, args, timeout_ms=5000):
        endpoint, payload = self.envelope(name, api, args, timeout_ms)
        return self.decode_answer(payload, self.send_envelope(endpoint, api, payload))


def main():
    if len(sys.argv) != 4:
        raise ValueError('test facade requires PORT SERVICE API_ID')
    registry = {}
    for line in os.environ['TCU_AUTH_CONFIG'].splitlines():
        actor, role, instance, key = line.split()
        registry[actor] = {'role': role, 'instance': instance, 'key': key}
    actor = os.environ['TCU_ID']
    request = json.load(sys.stdin)
    # Stats requests historically omitted their own deadline. Supply only that
    # DTO default; explicitly expired business deadlines must reach the service.
    if request.get('operation') == 'GetStats' and 'call_deadline_mono_ns' not in request:
        request['call_deadline_mono_ns'] = time.monotonic_ns() + 1500000000
    client = RawClient(int(sys.argv[1]), actor, registry)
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
