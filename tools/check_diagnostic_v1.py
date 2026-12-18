#!/usr/bin/env python3
"""Independent Diagnostic V1 verification helpers and integration runner.

Record decoding is deliberately independent from production serialization.
The runner starts native IPC and independent ADA, RemoteDiag, MCU and ECU processes.
Kernel SocketCAN evidence remains separate from the labelled userspace frame profile.
"""
import argparse
from dataclasses import dataclass, field
import hashlib
import json
import os
import queue
import secrets
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import struct
import uuid


RECORD_HEADER = struct.Struct('>HBB16sQQIHHIIHHQ')
assert RECORD_HEADER.size == 64


@dataclass(frozen=True)
class Record:
    api_major: int
    record_type: int
    flags: int
    mcu_boot_id: str
    transfer_id: int
    sequence: int
    response_id: int
    bus_id: int
    responder_id: int
    offset: int
    total_length: int
    data_len: int
    result_code: int
    rx_monotonic_ns: int
    data: bytes
    raw: bytes

    @property
    def end_pdu(self):
        return bool(self.flags & 1)


def canonical_hex(value):
    if not isinstance(value, str) or len(value) % 2 or not re.fullmatch('[0-9A-F]*', value):
        raise ValueError('bytes must be canonical uppercase even-length hex')
    return bytes.fromhex(value)


def decode_record(record_hex):
    raw = canonical_hex(record_hex)
    if not 64 <= len(raw) <= 320:
        raise ValueError('record length outside 64..320 bytes')
    values = list(RECORD_HEADER.unpack_from(raw))
    values[3] = str(uuid.UUID(bytes=values[3]))
    record = Record(*values, raw[64:], raw)
    if record.api_major != 1 or record.record_type not in (1, 2, 3):
        raise ValueError('unsupported record major/type')
    if record.flags & ~1 or len(raw) != 64 + record.data_len:
        raise ValueError('invalid record flags/exact data length')
    if not 0 <= record.result_code <= 35:
        raise ValueError('unknown MCU-SIM-1 result code')
    if record.record_type == 1:
        if not (record.response_id and record.bus_id and record.responder_id):
            raise ValueError('DATA requires response/source identity')
        if not 1 <= record.total_length <= 4095 or not 1 <= record.data_len <= 256:
            raise ValueError('DATA PDU/chunk length outside bounds')
        if record.result_code or record.offset % 256:
            raise ValueError('DATA has error code or unaligned chunk offset')
        end = record.offset + record.data_len
        if end > record.total_length or record.end_pdu != (end == record.total_length):
            raise ValueError('invalid END_PDU or total-length relationship')
        if not record.end_pdu and record.data_len != 256:
            raise ValueError('nonfinal DATA chunk must have 256 bytes')
    else:
        if record.flags or record.data_len or record.response_id or record.offset or record.total_length:
            raise ValueError('event record contains DATA-only fields')
        if record.record_type == 2 and record.result_code == 0:
            raise ValueError('TRANSPORT_ERROR requires nonzero result code')
    return record


@dataclass
class PduAssembly:
    identity: tuple | None = None
    total_length: int = 0
    timestamp: int = 0
    data: bytearray = field(default_factory=bytearray)
    complete: bool = False

    def append(self, record):
        if record.record_type != 1:
            raise ValueError('only DATA records belong to a PDU assembly')
        identity = (record.mcu_boot_id, record.transfer_id, record.response_id,
                    record.bus_id, record.responder_id)
        if self.identity is None:
            self.identity = identity
            self.total_length = record.total_length
            self.timestamp = record.rx_monotonic_ns
        if (identity != self.identity or self.total_length != record.total_length or
                self.timestamp != record.rx_monotonic_ns or self.complete):
            raise ValueError('PDU identity/length/time changed or data follows END_PDU')
        if record.offset != len(self.data):
            raise ValueError('noncontiguous/duplicate PDU chunk')
        self.data.extend(record.data)
        self.complete = record.end_pdu


def check_record_vectors(repo):
    source = repo / 'docs/swe1/examples/mcu-api-vectors.json'
    vectors = json.loads(source.read_text())
    raw_record = None
    for vector in vectors['vectors']:
        assembly = PduAssembly()
        previous = -1
        for item in vector['records']:
            record = decode_record(item['record_hex'])
            if record.sequence != previous + 1 or record.sequence != item['cursor']:
                raise AssertionError('fixture sequence/cursor mismatch')
            previous = record.sequence
            assembly.append(record)
            raw_record = record
        expected = canonical_hex(vector['pdu_hex'])
        if not assembly.complete or bytes(assembly.data) != expected:
            raise AssertionError('independent record assembly differs from fixture bytes')
        if 'sha256' in vector and hashlib.sha256(assembly.data).hexdigest() != vector['sha256']:
            raise AssertionError('fixture PDU digest mismatch')
        print(f'PASS record fixture {vector["name"]}: {len(assembly.data)} bytes')
    if raw_record is None:
        raise AssertionError('no record fixture')
    # Mutate fixed offsets directly; these exercise the oracle, not product code.
    mutations = [(0, 0xff), (2, 9), (3, 0x80), (54, 1)]
    for offset, replacement in mutations:
        raw = bytearray(raw_record.raw)
        raw[offset] = replacement
        try:
            decode_record(raw.hex().upper())
        except ValueError:
            continue
        raise AssertionError(f'oracle accepted invalid header mutation at {offset}')
    try:
        decode_record(raw_record.raw[:-1].hex().upper())
    except ValueError:
        pass
    else:
        raise AssertionError('oracle accepted truncated data')
    print('PASS record-oracle malformed major/type/flags/code/truncation checks')
    print('INFO fixture/oracle checks only; no V1 service integration evidence')



class IntegrationFailure(AssertionError):
    pass


def require(condition, message):
    if not condition:
        raise IntegrationFailure(message)


class V1Suite:
    """Black-box process/CLI harness; knows contracts, not service internals."""
    def __init__(self, args, root):
        self.args, self.root = args, root
        self.build = args.build_dir.resolve()
        self.cli = self.build / 'v1-client'
        self.driver = args.driver.resolve() if args.driver else self.build / 'binder/driver'
        self.simulator = args.simulator.resolve()
        self.children = []
        self.results = []
        self.counter = 0
        self.boot = None
        self.port = None
        self.sim_port = None
        self.trace = root / 'can-frames.jsonl'
        self.registry = {}
        roles = {'mcu': 'SERVICE', 'remote': 'DIAG_BRIDGE', 'ada': 'NETWORK_MANAGER',
                 'admin': 'TEST_ADMIN', 'tester': 'TESTER', 'other_ada': 'NETWORK_MANAGER'}
        for actor, role in roles.items():
            self.registry[actor] = {'role': role, 'instance': str(uuid.uuid4()),
                                    'key': secrets.token_hex(32).upper()}

    def env(self, actor, server=False):
        registry = self.registry if server else {actor: self.registry[actor]}
        return {**os.environ, 'TCU_V1_ID': actor,
                'TCU_V1_AUTH_JSON': json.dumps(registry, separators=(',', ':')),
                'IPC_LOG_LEVEL': 'DEBUG', 'IPC_LOG_CONSOLE': '0'}

    def start(self, name, command, actor=None, extra=None):
        folder = self.root / f'{len(self.children):02d}-{name}'
        folder.mkdir()
        env = self.env(actor, True) if actor else dict(os.environ)
        env.update({'IPC_LOG_DIR': str(folder / 'logs'), 'IPC_LOG_CONSOLE': '0'})
        if extra:
            env.update(extra)
        process = subprocess.Popen([str(arg) for arg in command], cwd=folder, env=env,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        lines, history = queue.Queue(), []
        def consume():
            for line in process.stdout:
                line = line.rstrip()
                history.append(line)
                lines.put(line)
            lines.put(None)
        reader = threading.Thread(target=consume, daemon=True)
        reader.start()
        child = {'process': process, 'reader': reader, 'lines': lines,
                 'history': history, 'folder': folder, 'name': name}
        self.children.append(child)
        return child

    def ready(self, child, prefix):
        deadline = time.monotonic() + 12
        while time.monotonic() < deadline:
            try:
                line = child['lines'].get(timeout=max(.01, deadline-time.monotonic()))
            except queue.Empty:
                break
            if line is None:
                break
            if line.startswith(prefix):
                return line
        raise IntegrationFailure(f'{child["name"]} readiness failed, exit={child["process"].poll()}, '
                                 f'output={child["history"][-8:]}')

    def stop(self, child, check=True):
        process = child['process']
        if process.poll() is None:
            process.send_signal(signal.SIGTERM)
            try:
                code = process.wait(timeout=6)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)
                raise IntegrationFailure(f'{child["name"]} did not stop within 6s test allowance')
        else:
            code = process.returncode
        child['reader'].join(timeout=1)
        if check:
            require(code in (0, -signal.SIGTERM), f'{child["name"]} exit={code}')
        return code

    def launch(self):
        for executable in (self.cli, self.driver, self.build/'mcu-service',
                           self.build/'remotediag-service', self.build/'ada-service'):
            require(executable.exists(), f'missing executable {executable}')
        self.router = self.start('driver', [self.driver, 0])
        self.port = int(self.ready(self.router, 'READY driver ').split()[-1])
        self.start_simulator('none')
        self.start_mcu()
        self.remote = self.start('remote', [self.build/'remotediag-service', self.port], 'remote')
        self.ready(self.remote, 'READY tcu.remotediag ')
        self.ada = self.start('ada', [self.build/'ada-service', self.port], 'ada')
        self.ready(self.ada, 'READY tcu.ada ')
        self.capabilities()

    def start_simulator(self, fault):
        port = self.sim_port or 0
        self.sim = self.start('ecu-'+fault, [sys.executable, self.simulator, '--port', port,
                                           '--trace', self.trace, '--fault', fault])
        self.sim_port = int(self.ready(self.sim, 'READY ecu-simulator ').split()[-1])
        self.sim_fault = fault

    def set_simulator(self, fault):
        if self.sim_fault == fault:
            return
        self.stop(self.sim)
        self.start_simulator(fault)

    def start_mcu(self):
        self.mcu_process = self.start('mcu', [self.build/'mcu-service', self.port], 'mcu',
                                     {'TCU_MCU_TRANSPORT': 'simcan', 'TCU_SIMCAN_HOST': '127.0.0.1',
                                      'TCU_SIMCAN_PORT': str(self.sim_port)})
        self.ready(self.mcu_process, 'READY tcu.mcu ')

    def call(self, actor, service, api_id, request, timeout=22, wrong_key=False):
        self.counter += 1
        folder = self.root / 'clients'
        folder.mkdir(exist_ok=True)
        env = self.env(actor)
        env['IPC_LOG_DIR'] = str(folder/'logs')
        env['TCU_V1_CALL_TIMEOUT_MS'] = str(min(60000, max(500, int(timeout*1000)-1000)))
        if wrong_key:
            bad = dict(self.registry[actor])
            bad['key'] = secrets.token_hex(32).upper()
            env['TCU_V1_AUTH_JSON'] = json.dumps({actor: bad})
        started = time.monotonic()
        result = subprocess.run([str(self.cli), str(self.port), service, str(api_id)],
                                input=json.dumps(request), cwd=folder, env=env, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout)
        elapsed = time.monotonic()-started
        if wrong_key:
            require(result.returncode != 0, 'tampered key was accepted')
            return {'transport_rejected': True, 'elapsed_ms': elapsed*1000}
        require(result.returncode == 0,
                f'{actor}->{service} transport failed rc={result.returncode}: {result.stderr[-500:]}')
        try:
            value = json.loads(result.stdout)
        except json.JSONDecodeError as error:
            raise IntegrationFailure(f'CLI did not emit exactly one JSON document: {result.stdout[-500:]}') from error
        require(isinstance(value, dict), 'CLI result is not a JSON object')
        return value

    def mcu(self, operation, arguments=None, actor='admin', deadline_ms=1500, boot=None,
            wrong_key=False):
        envelope = {'api_major': 1, 'rpc_id': str(uuid.uuid4()),
                    'caller_instance_id': self.registry[actor]['instance'],
                    'call_deadline_mono_ns': str(time.monotonic_ns()+deadline_ms*1_000_000),
                    'operation': operation, 'arguments': arguments or {}}
        if operation != 'GetCapabilities' or boot:
            envelope['expected_mcu_boot_id'] = boot or self.boot
        return self.call(actor, 'tcu.mcu', 0x1201, envelope, wrong_key=wrong_key)

    def capabilities(self):
        reply = self.mcu('GetCapabilities', actor='ada')
        require(reply.get('code') == 0, f'GetCapabilities: {reply.get("error")}')
        self.boot = reply['mcu_boot_id']
        return reply['result']

    def ok(self, reply, operation='MCU call'):
        require(reply.get('code') == 0, f'{operation} rejected: {reply.get("error")}')
        return reply.get('result') or {}

    def stats(self):
        return self.ok(self.mcu('GetStats'), 'GetStats')

    def configure(self, faults=None):
        deadline = time.monotonic()+5
        while time.monotonic() < deadline:
            reply = self.mcu('ConfigureFaults', {'faults': faults or {}})
            if reply.get('code') == 0:
                return
            require(reply.get('code') in (5, 17, 33), f'ConfigureFaults unexpected {reply.get("error")}')
            time.sleep(.05)
        raise IntegrationFailure('MCU failed to become inactive for fault configuration')

    def diag(self, uds='22F190', target='ECU_A', addressing='PHYSICAL', deadline_ms=14000,
             actor='tester', **fields):
        request = {'api_major': 1, 'operation': 'Execute', 'request_id': str(uuid.uuid4()),
                   'addressing': addressing, 'target': target, 'uds_hex': uds,
                   'call_deadline_mono_ns': str(time.monotonic_ns()+deadline_ms*1_000_000)}
        request.update(fields)
        result = self.call(actor, 'tcu.ada', 0x1101, request)
        require(result.get('request_id') == request['request_id'], 'ADA lost original request identity')
        return result

    def require_error(self, result, expected):
        choices = {expected} if isinstance(expected, str) else set(expected)
        require(result.get('error') in choices,
                f'expected {sorted(choices)}, observed {result.get("error")}: {result.get("detail", "")}')

    def frames(self):
        if not self.trace.exists():
            return []
        return [json.loads(line) for line in self.trace.read_text().splitlines()]

    def uds_count(self, uds):
        expected = bytes.fromhex(uds)
        count = 0
        for frame in self.frames():
            if frame['direction'] != 'MCU_TX':
                continue
            data = bytes.fromhex(frame['data'])
            if data[0] >> 4 == 0 and data[1:1+(data[0]&15)] == expected:
                count += 1
        return count

    def responses(self, result):
        return [canonical_hex(item['uds_hex']) for item in result.get('responses', [])]

    def acquire(self, network='PN_CAN_1', acquire_id=None, actor='ada'):
        args = {'network_id': network, 'acquire_id': acquire_id or str(uuid.uuid4()), 'attempt_no': 1,
                'expected_profile_revision': 1, 'requested_lease_ms': 120000}
        result = self.ok(self.mcu('AcquireNetwork', args, actor=actor, deadline_ms=2500), 'AcquireNetwork')
        return args, result

    def release(self, lease, actor='ada'):
        args = {'lease_token': lease['lease_token'], 'server_generation': lease.get('server_generation', self.boot),
                'profile_generation': lease.get('profile_generation', 1),
                'network_epoch': lease.get('network_epoch', 1)}
        return self.mcu('ReleaseNetwork', args, actor=actor)

    def begin(self, lease, uds='22F190', operation_id=None, lifetime=8000):
        args = {'operation_id': operation_id or str(uuid.uuid4()), 'expected_profile_revision': 1,
                'addressing': 'PHYSICAL', 'branches': [{'bus_id': 1, 'network_id': 'PN_CAN_1',
                'lease_token': lease['lease_token'], 'target_id': 1}], 'uds_hex': uds,
                'tx_budget_ms': 3000, 'lifetime_ms': lifetime}
        reply = self.mcu('BeginTransfer', args, actor='remote', deadline_ms=4000)
        return args, reply

    def close(self, handle):
        return self.mcu('CloseTransfer', {'transfer_handle': handle, 'reason': 'tester_finished'}, actor='remote')

    def read(self, handle, cursor=0, wait_ms=1000):
        return self.mcu('ReadChunk', {'transfer_handle': handle, 'cursor': str(cursor),
                                    'max_wait_ms': wait_ms}, actor='remote', deadline_ms=1500)

    def read_data(self, handle, cursor=0, timeout=6):
        deadline = time.monotonic()+timeout
        while time.monotonic() < deadline:
            reply = self.read(handle, cursor)
            if reply.get('code') == 27:
                continue
            result = self.ok(reply, 'ReadChunk')
            return decode_record(result['record_hex'])
        raise IntegrationFailure('DATA record did not arrive before test wait bound')

    def physical_vin(self):
        self.configure()
        self.set_simulator('none')
        before = self.uds_count('22F190')
        result = self.diag()
        self.require_error(result, 'OK')
        expected = b'\x62\xf1\x90TCUDEMO0000000001'
        require(expected in self.responses(result), 'VIN response differs from independent simulator expectation')
        require(any(item.get('source_ecu') == 'ECU_A' for item in result['responses']), 'ECU_A source missing')
        require(self.uds_count('22F190')-before == 1, 'physical main request not sent exactly once')
        require(self.stats().get('leases', 0) == 0, 'ADA left a usable lease after final result')
        return 'exact20-byte VIN/source and one main TX'

    def dtc_reset(self):
        self.configure()
        for uds, prefix in [('1901FF', '5901'), ('1902FF', '5902'), ('1903', '5903'), ('1101', '5101')]:
            result = self.diag(uds)
            self.require_error(result, 'OK')
            require(any(value.hex().upper().startswith(prefix) for value in self.responses(result)), f'{uds} positive missing')
        return '0x19 sub01/02/03 and0x11 response-only simulator'

    def reject_before_tx(self):
        self.configure()
        before = len([f for f in self.frames() if f['direction'] == 'MCU_TX' and bytes.fromhex(f['data'])[0]>>4 == 0])
        cases = [('', 'ECU_A', 'PHYSICAL', {'INVALID_REQUEST'}),
                 ('22F190', 'UNKNOWN_ECU', 'PHYSICAL', {'UNKNOWN_TARGET'}),
                 ('22F190', 'ECU_A', 'BAD_ADDRESSING', {'INVALID_REQUEST'}),
                 ('22F1', 'ECU_A', 'PHYSICAL', {'INVALID_REQUEST'}),
                 ('99', 'ECU_A', 'PHYSICAL', {'UNSUPPORTED_OPERATION'}),
                 ('22F190', 'CURRENT_TCU', 'PHYSICAL', {'BACKEND_UNAVAILABLE'})]
        for uds, target, addressing, errors in cases:
            self.require_error(self.diag(uds,target,addressing), errors)
        after = len([f for f in self.frames() if f['direction'] == 'MCU_TX' and bytes.fromhex(f['data'])[0]>>4 == 0])
        require(before == after, 'rejected request caused a CAN SF transmission')
        return 'malformed/unknown/unsupported and unavailable CURRENT_TCU requests produced zero diagnostic SFs'

    def invalid_response(self):
        self.configure()
        self.set_simulator('wrong_did')
        try:
            result = self.diag()
            self.require_error(result, 'INVALID_RESPONSE')
            require(any(data.startswith(bytes.fromhex('62F191')) for data in self.responses(result)), 'raw invalid response was discarded')
        finally:
            self.set_simulator('none')
        return 'wrong DID rejected and raw bytes retained'

    def negative_response(self):
        self.configure()
        self.set_simulator('nrc')
        try:
            result = self.diag()
            self.require_error(result, 'ECU_NEGATIVE_RESPONSE')
            require(bytes.fromhex('7F2231') in self.responses(result), 'NRC31 raw PDU changed')
        finally:
            self.set_simulator('none')
        return 'ECU NRC31 distinct from platform/transport errors'

    def pending(self):
        self.configure()
        before = self.uds_count('22F1A1')
        result = self.diag('22F1A1')
        self.require_error(result, 'OK')
        pdus = self.responses(result)
        require(bytes.fromhex('7F2278') in pdus, 'pending PDU missing')
        require(any(value.startswith(bytes.fromhex('62F1A1')) for value in pdus), 'final positive after pending missing')
        require(self.uds_count('22F1A1')-before == 1, 'pending handling retransmitted the main request')
        return 'NRC78 then final positive on same context; main TX1'

    def network_retry(self):
        def require_cold_network():
            deadline=time.monotonic()+5
            while time.monotonic()<deadline:
                state=self.ok(self.mcu('GetNetworkState',{'network_id':'PN_CAN_1'},actor='ada'))
                if state.get('state')=='OFF':
                    return
                time.sleep(.02)
            raise IntegrationFailure('network retry fixture did not reach OFF before failure injection')
        require_cold_network()
        self.configure({'network_ready_failures': 1})
        before = self.stats().get('network_start_attempts', 0)
        self.require_error(self.diag(), 'OK')
        require(self.stats().get('network_start_attempts', 0)-before == 2, 'retry success did not use exactly2 start attempts')
        require_cold_network()
        self.configure({'network_ready_failures': 10})
        before_tx = self.uds_count('22F190')
        self.require_error(self.diag(), 'NETWORK_PREPARATION_FAILED')
        require(self.uds_count('22F190') == before_tx, 'main TX occurred after permanent PN failure')
        require(self.stats().get('leases', 0) == 0, 'failed preparation leaked usable lease')
        self.configure()
        return 'bounded retry once-success and permanent failure before main TX'

    def session_failure(self):
        self.configure()
        self.set_simulator('nrc')
        before = self.uds_count('22F1A0')
        try:
            result = self.diag('22F1A0')
            self.require_error(result, 'SESSION_PREPARATION_FAILED')
            require(self.uds_count('22F1A0') == before, 'main request sent after failed1003 preparation')
            require(bytes.fromhex('7F1031') in self.responses(result), 'session NRC was not preserved')
        finally:
            self.set_simulator('none')
        return 'failed extended-session response prevents main request'

    def functional(self):
        self.configure()
        first = self.diag('22F190', 'GROUP_ALL', 'FUNCTIONAL')
        self.require_error(first, 'OK')
        require(any(pdu.startswith(bytes.fromhex('62F190')) for pdu in self.responses(first)), 'functional first-positive missing')
        self.configure()
        collected = self.diag('1901FF', 'GROUP_ALL', 'FUNCTIONAL')
        self.require_error(collected, 'OK')
        require({item.get('source_ecu') for item in collected.get('responses', [])} == {'ECU_A','ECU_B','ECU_C'},
                'functional collection did not retain all configured sources/buses')
        return 'VIN FIRST_POSITIVE and DTC collect-window with3source ECUs'

    def long_pdu(self):
        self.configure()
        before = self.uds_count('22F1A0')
        maintenance_before = self.uds_count('3E80')
        result = self.diag('22F1A0')
        self.require_error(result, 'OK')
        expected = bytes.fromhex('62F1A0') + bytes(i&255 for i in range(4092))
        require(expected in self.responses(result), '4095byte response differs byte-for-byte')
        require(self.uds_count('22F1A0')-before == 1, 'long response caused duplicate main TX')
        traffic = self.frames()
        require(any(bytes.fromhex(item['data'])[0]>>4 == 1 for item in traffic if item['direction']=='ECU_TX'), 'no actual FF on bus')
        require(any(bytes.fromhex(item['data'])[0]>>4 == 2 for item in traffic if item['direction']=='ECU_TX'), 'no actual CF on bus')
        require(any(bytes.fromhex(item['data'])[0]>>4 == 3 for item in traffic if item['direction']=='MCU_TX'), 'no actual FC on bus')
        maintenance_count=self.uds_count('3E80')-maintenance_before
        require(maintenance_count>=1,'extended-session long request had no actual TesterPresent3E80')
        require(any(item['direction']=='MCU_TX' and item['can_id']=='7DF' and
                    bytes.fromhex(item['data'])[1:3]==bytes.fromhex('3E80') for item in traffic),
                'TesterPresent did not use the configured functional CAN ID')
        return f'actual FF/CF/FC transfer, exact4095-byte reconstructed PDU and{maintenance_count}functional TesterPresent3E80'

    def partial_data(self):
        self.configure({'read_delay_after_chunks': 2, 'read_delay_ms': 6000})
        try:
            result = self.diag('22F1A2')
            self.require_error(result, 'RESPONSE_TIMEOUT')
            parts = result.get('partial_data', [])
            require(len(parts) == 1, 'expected one partial API PDU')
            part = parts[0]
            expected = bytes.fromhex('62F1A2') + bytes(i&255 for i in range(4092))
            require(part.get('expected_length') == 4095 and part.get('received_length') == 512, 'wrong partial lengths')
            require(canonical_hex(part.get('prefix_hex', '')) == expected[:512], 'partial prefix differs from verified first512 bytes')
            require(not any(data.startswith(bytes.fromhex('62F1A2')) for data in self.responses(result)), 'prefix exposed as a complete PDU')
        finally:
            self.configure()
        return '512 verified API bytes of a4095 PDU; incomplete+timeout, no false success'

    def isotp_failure(self):
        self.configure()
        self.set_simulator('drop_cf')
        try:
            result = self.diag('22F1A0')
            require(result.get('error') != 'OK', 'incomplete ISO-TP PDU treated as success')
            require(not result.get('partial_data'), 'invented API prefix from incomplete ISO-TP')
            require(not any(data.startswith(bytes.fromhex('62F1A0')) for data in self.responses(result)), 'incomplete PDU leaked as complete')
        finally:
            self.set_simulator('none')
        return 'CF loss reported without invented API data prefix'

    def corrupt_record(self):
        self.configure({'corrupt_record': True})
        try:
            result = self.diag()
            self.require_error(result, {'REMOTE_ERROR', 'INVALID_RESPONSE'})
            require(not any(pdu.startswith(bytes.fromhex('62F190')) for pdu in self.responses(result)), 'corrupt record became a positive PDU')
        finally:
            self.configure()
        return 'record integrity fault rejected before successful ADA response'

    def timeout_no_replay(self):
        self.configure()
        self.set_simulator('silence')
        before = self.uds_count('22F190')
        started = time.monotonic()
        try:
            self.require_error(self.diag(deadline_ms=4000), 'RESPONSE_TIMEOUT')
            require(time.monotonic()-started < 4.1, 'response wait exceeded semantic caller deadline')
            require(self.uds_count('22F190')-before == 1, 'timeout retransmitted main request')
        finally:
            self.set_simulator('none')
        return 'bounded no-response outcome, main request sent once'

    def direct_idempotence_cursor(self):
        self.configure()
        _, lease = self.acquire()
        handle = None
        before = self.uds_count('22F190')
        try:
            args, first = self.begin(lease)
            result = self.ok(first, 'BeginTransfer')
            handle = result['transfer_handle']
            replay = self.ok(self.mcu('BeginTransfer', args, actor='remote', deadline_ms=4000))
            require(replay['transfer_handle'] == handle and replay.get('replayed'), 'identical Begin did not replay same handle')
            changed = dict(args, uds_hex='22F191')
            require(self.mcu('BeginTransfer', changed, actor='remote', deadline_ms=4000).get('code') == 18, 'changed Begin ID was not conflicted')
            require(self.uds_count('22F190')-before == 1, 'idempotent Begin emitted more than one request')
            record = self.read_data(handle)
            replay_record = self.read_data(handle)
            require(record.raw == replay_record.raw, 'retained cursor replay changed bytes/timestamp')
            future = self.mcu('AckRecords', {'transfer_handle':handle, 'through_sequence':'10'}, actor='remote')
            require(future.get('code') in (1,29), 'future/unread ACK accepted')
            require(self.read_data(handle).raw == record.raw, 'invalid ACK released unread/unacked data')
            self.ok(self.mcu('AckRecords', {'transfer_handle':handle, 'through_sequence':'0'}, actor='remote'))
            self.ok(self.mcu('AckRecords', {'transfer_handle':handle, 'through_sequence':'0'}, actor='remote'))
            require(self.read(handle,0,0).get('code') == 28, 'ACKed cursor not expired')
            self.ok(self.close(handle))
            self.ok(self.close(handle))
            require(self.read(handle,0,0).get('code') == 32, 'closed data handle remained readable')
        finally:
            if handle:
                self.close(handle)
            self.release(lease)
        return 'stable Begin replay/no retransmit/conflict; cursor replay, ACK bound and close idempotence'

    def auth_deadline(self):
        self.configure()
        require(self.mcu('GetStats', actor='tester').get('code') == 2, 'TESTER acquired TEST_ADMIN privileges')
        self.mcu('GetStats', wrong_key=True)
        request = {'api_major':1,'rpc_id':str(uuid.uuid4()), 'caller_instance_id':self.registry['ada']['instance'],
                   'expected_mcu_boot_id':self.boot,'operation':'AcquireNetwork',
                   'call_deadline_mono_ns':str(time.monotonic_ns()-1),
                   'arguments':{'network_id':'PN_CAN_1','acquire_id':str(uuid.uuid4()),'attempt_no':1,
                                'expected_profile_revision':1,'requested_lease_ms':120000}}
        before = self.stats().get('leases', 0)
        reply = self.call('ada','tcu.mcu',0x1201,request)
        require(reply.get('code') == 7, 'expired call deadline admitted a resource')
        require(self.stats().get('leases', 0) == before, 'expired request changed lease state')
        _, lease = self.acquire()
        try:
            require(self.release(lease, 'other_ada').get('code') == 2, 'wrong NETWORK_MANAGER owner released another lease')
        finally:
            self.release(lease)
        return 'wrong role/key/owner and expired call rejected before resource side effect; wire replay not exercised'

    def cancel_progress(self):
        self.configure()
        self.set_simulator('silence')
        _, lease = self.acquire()
        handle = None
        try:
            _, begin = self.begin(lease)
            handle = self.ok(begin)['transfer_handle']
            with ThreadPoolExecutor(max_workers=2) as pool:
                read = pool.submit(self.read, handle, 0, 1000)
                time.sleep(.1)
                started = time.monotonic()
                self.ok(self.mcu('GetNetworkState', {'network_id':'PN_CAN_1'}, actor='ada'))
                query_ms = (time.monotonic()-started)*1000
                started = time.monotonic()
                self.ok(self.mcu('CancelTransfer', {'transfer_handle':handle,'reason':'test_cancel'}, actor='remote'))
                cancel_ms = (time.monotonic()-started)*1000
                require(query_ms < 200 and cancel_ms < 200,
                        f'control starved behind ReadChunk: query={query_ms:.1f}ms cancel={cancel_ms:.1f}ms')
                reply = read.result(timeout=2)
                if reply.get('code') == 0:
                    terminal = decode_record(reply['result']['record_hex'])
                    require(terminal.record_type == 3 and terminal.result_code == 31, 'cancel did not unblock Read with terminal')
                else:
                    require(reply.get('code') in (27,31), 'unexpected pending Read result after cancel')
            self.ok(self.mcu('CancelTransfer', {'transfer_handle':handle,'reason':'duplicate'}, actor='remote'))
            self.ok(self.close(handle))
        finally:
            if handle:
                self.close(handle)
            self.release(lease)
            self.set_simulator('none')
        return f'Read1s did not block control: full CLI query{query_ms:.1f}ms/cancel{cancel_ms:.1f}ms; strict100ms method ceiling needs separate trace'

    def lease_idempotence(self):
        self.configure()
        args, lease = self.acquire()
        try:
            repeated = self.ok(self.mcu('AcquireNetwork', args, actor='ada', deadline_ms=2500))
            require(repeated['lease_token'] == lease['lease_token'], 'duplicate acquisition created a different token')
            require(repeated['remaining_lease_ms'] <= lease['remaining_lease_ms'], 'duplicate Acquire extended expiry')
            require(self.stats().get('leases') == 1, 'duplicate Acquire added lease demand')
            wrong = dict(args, network_id='PN_CAN_2')
            require(self.mcu('AcquireNetwork', wrong, actor='ada', deadline_ms=2500).get('code') == 11, 'Acquire ID conflict not rejected')
            renew = {'lease_token':lease['lease_token'], 'renew_id':str(uuid.uuid4()),
                     'server_generation':self.boot,'profile_generation':1,'network_epoch':lease['network_epoch']}
            first = self.ok(self.mcu('RenewNetwork',renew,actor='ada'))
            second = self.ok(self.mcu('RenewNetwork',renew,actor='ada'))
            require(second.get('remaining_lease_ms',120000) <= first.get('remaining_lease_ms',120000), 'duplicate renew extended expiry')
        finally:
            self.release(lease)
        return 'Acquire same token/one demand, conflict rejection and renewal idempotence;120s expiry/300s tombstone not elapsed'

    def queue_saturation(self):
        self.configure()
        self.set_simulator('silence')
        observed=[]
        monitor_stop=threading.Event()
        def monitor():
            while not monitor_stop.is_set():
                value=self.call('admin','tcu.ada',0x1101,{'api_major':1,'operation':'GetStats'})
                if value.get('error')=='OK':
                    observed.append((int(value.get('active',0)),int(value.get('queued',0))))
                monitor_stop.wait(.04)
        try:
            monitor_thread=threading.Thread(target=monitor,daemon=True)
            monitor_thread.start()
            barrier=threading.Barrier(12)
            def request():
                barrier.wait(timeout=5)
                return self.diag(deadline_ms=14500)
            with ThreadPoolExecutor(max_workers=12) as pool:
                replies=list(pool.map(lambda _:request(),range(12)))
            monitor_stop.set()
            monitor_thread.join(timeout=3)
            errors=[reply.get('error') for reply in replies]
            require('QUEUE_FULL' in errors, 'simultaneous burst did not expose own queue saturation')
            require(all(error!='OK' for error in errors), 'silent ECU produced a diagnostic success')
            require(observed and max(active for active,_ in observed)<=1, 'more than one ADA execution active')
            require(max(queued for _,queued in observed)<=8, 'ADA waiting queue exceeded8')
            require(max(queued for _,queued in observed)>0, 'queue monitor never observed a queued request')
        finally:
            monitor_stop.set()
            self.set_simulator('none')
        return f'12 concurrent tester calls; QUEUE_FULL={errors.count("QUEUE_FULL")}, peakqueued={max(q for _,q in observed)}, active<=1'

    def maintenance(self):
        self.configure()
        _,lease=self.acquire()
        before=self.uds_count('3E80')
        args={'bus_id':1,'group_id':1,'network_id':'PN_CAN_1','lease_token':lease['lease_token'],
              'expected_profile_revision':1,'uds_hex':'3E80'}
        try:
            self.ok(self.mcu('SendMaintenance',args,actor='ada',deadline_ms=100))
            require(self.uds_count('3E80')-before==1,'maintenance did not transmit exactly one3E80 SF')
            require(self.stats().get('active_transfers',0)==0,'maintenance created a main transfer')
            require(self.mcu('SendMaintenance',args,actor='remote',deadline_ms=100).get('code')==2,
                    'DIAG_BRIDGE acquired maintenance privilege')
            immediate=self.mcu('SendMaintenance',args,actor='ada',deadline_ms=100)
            require(immediate.get('code')==5,'maintenance rate limit not enforced')
            require(self.uds_count('3E80')-before==1,'rate-limited call transmitted another frame')
            bad=dict(args,uds_hex='3E00')
            require(self.mcu('SendMaintenance',bad,actor='ada',deadline_ms=100).get('code')==1,
                    'generic maintenance payload accepted')
        finally:
            self.release(lease)
        return 'authorized exact3E80, no main transfer, wrongrole/wrongpayload/rate denied'

    def lease_capacity(self):
        self.configure()
        leases=[]
        try:
            for i in range(64):
                _,lease=self.acquire('PN_CAN_1' if i%2==0 else 'PN_CAN_2')
                leases.append(lease)
            reply=self.mcu('AcquireNetwork',{'network_id':'PN_CAN_1','acquire_id':str(uuid.uuid4()),
                                           'attempt_no':1,'expected_profile_revision':1,
                                           'requested_lease_ms':120000},actor='ada',deadline_ms=2500)
            require(reply.get('code')==6,'65th lease admitted beyond global64 slots')
            require(self.stats().get('leases')==64,'reported live lease count differs from64')
        finally:
            for lease in leases:
                self.release(lease)
        require(self.stats().get('leases')==0,'released capacity fixture left live leases')
        cache_detail='1024cache exhaustion not executed'
        if self.args.exhaust_id_cache:
            used=self.stats().get('idempotency_entries',0)
            require(isinstance(used,int) and 0<=used<=1024,'invalid network idempotency counter')
            last=None
            for index in range(used,1024):
                last={'network_id':'PN_CAN_1','acquire_id':str(uuid.uuid4())}
                self.ok(self.mcu('ReleaseNetwork',last,actor='ada'),'retained cancellation tombstone')
                if (index+1)%256==0:
                    print(f'INFO DV1-22: network idempotency entries {index+1}/1024',flush=True)
            require(self.stats().get('idempotency_entries')==1024,'idempotency table did not reach exact1024 slots')
            overflow={'network_id':'PN_CAN_1','acquire_id':str(uuid.uuid4())}
            require(self.mcu('ReleaseNetwork',overflow,actor='ada').get('code')==6,'1025th network ID admitted')
            if last:
                self.ok(self.mcu('ReleaseNetwork',last,actor='ada'),'retained cancellation replay at capacity')
            require(self.stats().get('idempotency_entries')==1024,'overflow/replay changed retained ID count')
            require(self.stats().get('leases')==0,'cancellation cache fill created a live lease')
            cache_detail='1024network-ID tombstones retained,1025th rejected,existing replay safe'
        return f'64 global lease slots admitted,65th rejected,post-release zero;{cache_detail};32PDU/64KiB ceilings not exhausted'

    def restart_stale(self):
        self.configure()
        _, lease = self.acquire()
        old_boot = self.boot
        self.stop(self.mcu_process)
        self.start_mcu()
        cap = self.capabilities()
        require(self.boot != old_boot, 'MCU restart reused boot UUID')
        reply = self.mcu('RenewNetwork', {'lease_token':lease['lease_token'],'renew_id':str(uuid.uuid4()),
                                        'server_generation':old_boot,'profile_generation':1,
                                        'network_epoch':lease['network_epoch']},actor='ada',boot=old_boot)
        require(reply.get('code') == 15, 'old boot/token accepted after restart')
        require(self.stats().get('leases') == 0, 'old lease resurrected across boot')
        return f'fresh MCU boot/generation and old token rejection; profile={cap.get("profile_id")}'

    def shutdown_case(self):
        self.configure()
        self.set_simulator('none')
        _,lease=self.acquire()
        frame_start=len(self.frames())
        _,begin=self.begin(lease,uds='22F1A0')
        handle=self.ok(begin,'Begin long transfer for active shutdown')['transfer_handle']
        deadline=time.monotonic()+2
        observed_cf=0
        while time.monotonic()<deadline:
            observed_cf=sum(item['direction']=='ECU_TX' and int(item['data'][:2],16)>>4==2
                            for item in self.frames()[frame_start:])
            if observed_cf>=8:
                break
            time.sleep(.005)
        require(8<=observed_cf<585,'shutdown fixture did not observe an incomplete long ISO-TP receive')
        require(self.stats().get('active_transfers')==1,'long RX was not active before shutdown')
        with ThreadPoolExecutor(max_workers=1) as pool:
            pending=pool.submit(self.read,handle,0,1000)
            time.sleep(.03)
            require(not pending.done(),'ReadChunk did not remain pending during long receive')
            started=time.monotonic()
            mcu_exit=self.stop(self.mcu_process)
            require(mcu_exit==0,'MCU did not complete graceful shutdown/destructor path with exit0')
            stop_ms=(time.monotonic()-started)*1000
            try:
                reply=pending.result(timeout=2)
            except IntegrationFailure as error:
                require('transport failed rc=' in str(error),'pending Read failed for an unrelated reason')
                read_outcome='transport disconnected'
            else:
                if reply.get('code')==0:
                    terminal=decode_record(reply['result']['record_hex'])
                    require(terminal.record_type==3 and terminal.result_code==31,
                            'shutdown Read reported data/positive completion instead of cancellation')
                    read_outcome='CANCELLED terminal'
                else:
                    require(reply.get('code') in (4,31),'unexpected semantic result during shutdown')
                    read_outcome=reply.get('error','shutdown error')
        self.stop(self.ada)
        self.stop(self.remote)
        return (f'MCU SIGTERM during long RX after{observed_cf}CF completed in{stop_ms:.1f}ms; '
                f'exit0/pending Read={read_outcome}; all3services stopped within6s allowance, not universal5s proof')

    def run_case(self, case_id, action, full=True):
        started=time.monotonic_ns()
        try:
            detail=action()
            status='PASS' if full else 'PARTIAL'
        except Exception as error:
            status='FAIL'
            detail=f'{type(error).__name__}: {error}'
        elapsed=(time.monotonic_ns()-started)/1_000_000
        self.results.append({'id':case_id,'status':status,'detail':detail,'elapsed_ms':round(elapsed,3)})
        print(f'{status} {case_id}: {detail}',flush=True)
        return status!='FAIL'

    def execute(self):
        self.launch()
        cap=self.capabilities()
        require(cap.get('profile_id')=='SIMCAN-USERSPACE-V1','test backend was not explicitly labelled SIMCAN-USERSPACE-V1')
        actions=[('DV1-01',self.physical_vin,True),('DV1-02',self.dtc_reset,True),
                 ('DV1-03',self.reject_before_tx,True),('DV1-04',self.invalid_response,True),
                 ('DV1-05',self.negative_response,True),('DV1-06',self.pending,True),
                 ('DV1-07',self.network_retry,True),('DV1-08',self.session_failure,True),
                 ('DV1-09',self.functional,True),('DV1-10',self.long_pdu,True),
                 ('DV1-11',self.partial_data,True),('DV1-12',self.isotp_failure,True),
                 ('DV1-13',self.corrupt_record,True),('DV1-14',self.timeout_no_replay,True),
                 ('DV1-15/16',self.direct_idempotence_cursor,True),
                 ('DV1-17',self.cancel_progress,False),('DV1-19',self.auth_deadline,False),
                 ('DV1-21',self.lease_idempotence,False),('DV1-20',self.queue_saturation,True),
                 ('DV1-22',self.lease_capacity,False),('DV1-23',self.maintenance,True),
                 ('DV1-18',self.restart_stale,True),
                 ('DV1-24',self.shutdown_case,False)]
        requested={item.strip() for value in self.args.only for item in value.split(',') if item.strip()}
        available={case_id for case_id,_,_ in actions}|{'DV1-15','DV1-16'}
        require(not requested-available, f'unknown case filter: {sorted(requested-available)}')
        require(not self.args.exhaust_id_cache or requested=={'DV1-22'},
                '--exhaust-id-cache requires --only DV1-22; cache remains full until MCU restart')
        selected=lambda case_id: not requested or case_id in requested or (case_id=='DV1-15/16' and bool(requested&{'DV1-15','DV1-16'}))
        for case_id,action,full in actions:
            if selected(case_id) and not self.run_case(case_id,action,full) and self.args.fail_fast:
                break
        tested={item['id'] for item in self.results}
        for case_id,_,_ in actions:
            if case_id not in tested:
                detail='excluded by --only filter' if not selected(case_id) else 'not executed after earlier failure'
                self.results.append({'id':case_id,'status':'NOT_RUN','detail':detail,'elapsed_ms':0})
        self.results.append({'id':'KERNEL-CAN','status':'BLOCKED',
                             'detail':'AF_CAN/SocketCAN/CAN_ISOTP unavailable in selected Cloud','elapsed_ms':0})
        return not any(result['status']=='FAIL' for result in self.results)

    def cleanup(self):
        for child in reversed(self.children):
            try:
                self.stop(child,False)
            except Exception:
                child['process'].kill()
                child['process'].wait(timeout=3)
            if child['process'].stdout:
                child['process'].stdout.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--check-record-vectors', action='store_true')
    parser.add_argument('--build-dir',type=Path,default=Path('build/v1'))
    parser.add_argument('--driver',type=Path)
    parser.add_argument('--simulator',type=Path,default=Path('sourceCode/simulators/ecu_simulator.py'))
    parser.add_argument('--report',type=Path)
    parser.add_argument('--keep-artifacts',type=Path)
    parser.add_argument('--fail-fast',action='store_true')
    parser.add_argument('--exhaust-id-cache',action='store_true',
                        help='Extend DV1-22 with 1024 retained network IDs; use --only DV1-22 (saturates MCU until restart).')
    parser.add_argument('--only',action='append',default=[],metavar='CASE_ID',
                        help='Run selected case(s); repeat or separate IDs with commas. Other cases remain NOT_RUN.')
    args = parser.parse_args()
    if args.check_record_vectors:
        check_record_vectors(Path(__file__).resolve().parents[1])
        return
    scratch = None
    if args.keep_artifacts:
        root=args.keep_artifacts.resolve()
        root.mkdir(parents=True,exist_ok=False)
        root.chmod(0o700)
    else:
        scratch=tempfile.TemporaryDirectory(prefix='tcu-diagnostic-v1-')
        root=Path(scratch.name)
    suite=V1Suite(args,root)
    started=time.monotonic_ns()
    success=False
    try:
        success=suite.execute()
    except Exception as error:
        suite.results.append({'id':'HARNESS','status':'FAIL','detail':f'{type(error).__name__}: {error}'})
        print(f'FAIL HARNESS: {error}',flush=True)
    finally:
        suite.cleanup()
        report={'profile':'SIMCAN-USERSPACE-V1','case_filter':args.only,
                'exhaust_id_cache':args.exhaust_id_cache,'started_mono_ns':str(started),
                'ended_mono_ns':str(time.monotonic_ns()),'results':suite.results,
                'kernel_integration':'BLOCKED; AF_CAN errno97 in selected Cloud',
                'credentials':'ephemeral process environment; keys/tokens excluded from report'}
        if args.report:
            args.report.parent.mkdir(parents=True,exist_ok=True)
            args.report.write_text(json.dumps(report,indent=2)+'\n')
        if scratch:
            scratch.cleanup()
    raise SystemExit(0 if success else 1)


if __name__ == '__main__':
    main()
