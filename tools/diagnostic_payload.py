#!/usr/bin/env python3
"""Independent bounded binary DTO codec for the diagnostic TEST HARNESS only.

JSON belongs to fixture presentation. Service wire layouts below follow the
public binding .cpp contracts, without importing any production serializer.
"""
import struct


class Writer:
    def __init__(self):
        self.data = bytearray()

    def number(self, kind, value):
        self.data.extend(struct.pack('>' + kind, int(value)))

    def blob(self, value, maximum=64000):
        if len(value) > maximum:
            raise ValueError('binary field exceeds bound')
        self.number('I', len(value))
        self.data.extend(value)

    def text(self, value, maximum=64):
        self.blob(value.encode('utf-8'), maximum)


class Reader:
    def __init__(self, data):
        if len(data) > 65536:
            raise ValueError('binary message exceeds bound')
        self.data, self.position = data, 0

    def take(self, count):
        if count < 0 or self.position + count > len(self.data):
            raise ValueError('truncated binary payload')
        value = self.data[self.position:self.position + count]
        self.position += count
        return value

    def number(self, kind):
        return struct.unpack('>' + kind, self.take(struct.calcsize('>' + kind)))[0]

    def count(self, maximum):
        value = self.number('I')
        if value > maximum:
            raise ValueError('binary count exceeds bound')
        return value

    def boolean(self):
        value = self.number('B')
        if value > 1:
            raise ValueError('invalid binary boolean')
        return bool(value)

    def blob(self, maximum=64000):
        return self.take(self.count(maximum))

    def text(self, maximum=64):
        return self.blob(maximum).decode('utf-8')

    def finish(self):
        if self.position != len(self.data):
            raise ValueError('trailing binary payload')


# Explicit fixture schemas: (field name, scalar/DTO/list/optional contract).
# Bounds match the public binding, including per-field token/detail exceptions.
TEXT = ('text', 64)
TOKEN = ('text', 128)
DETAIL = ('text', 256)
BLOB = ('blob', 4095)
BOOL = 'bool'
U8, U16, U32, U64, I64 = 'B', 'H', 'I', 'Q', 'q'


def optional(kind):
    return ('optional', kind)


def vector(kind, maximum=36):
    return ('vector', kind, maximum)


def fields(spec):
    return tuple(spec)


GENERATION = fields([('server_generation', optional(TEXT)), ('profile_generation', optional(U32)), ('network_epoch', optional(U32))])
MCU_CALL = fields([('api_major', U32), ('rpc_id', TEXT), ('caller_instance_id', TEXT), ('expected_mcu_boot_id', optional(TEXT)), ('call_deadline_mono_ns', U64)])
HANDLE = fields([('mcu_boot_id', TEXT), ('transfer_id', U64)])
SELECTOR = fields([('transfer_handle', optional(HANDLE)), ('operation_id', optional(TEXT))])
LEASE = fields([(name, kind) for name, kind in [
    ('lease_token', TOKEN), ('network_id', TEXT), ('bus_id', U32), ('state', TEXT),
    ('server_generation', TEXT), ('mcu_boot_id', TEXT), ('profile_generation', U32),
    ('profile_revision', U32), ('network_epoch', U32), ('remaining_lease_ms', U64),
    ('replayed', BOOL), ('retryable', BOOL), ('activation_committed', BOOL)]])
ACQUISITION = fields([('state', TEXT), ('code', U32), ('retryable', BOOL), ('activation_committed', BOOL), ('lease', optional(LEASE))])
BRANCH = fields([('bus_id', U32), ('network_id', TEXT), ('lease_token', TOKEN), ('generation', GENERATION), ('target_id', optional(U32)), ('group_id', optional(U32))])
TX_OUTCOME = fields([('bus_id', U32), ('code', U32), ('error', TEXT), ('detail', DETAIL), ('status', TEXT), ('tx_monotonic_ns', U64)])
TRANSFER = fields([
    ('transfer_handle', HANDLE), ('operation_id', TEXT), ('state', TEXT), ('profile_revision', U32),
    ('tx_outcomes', vector(TX_OUTCOME, 2)), ('terminal_reason', TEXT), ('terminal_code', U32),
    ('next_sequence', U64), ('next_unread_cursor', U64), ('buffered_bytes', U64), ('pdu_count', U64),
    ('data_records', U64), ('error_events', U32), ('terminal_records_emitted', U32),
    ('terminal_mono_ns', U64), ('guard_started_mono_ns', U64), ('pins_released', BOOL),
    ('remaining_lifetime_ms', U64), ('replayed', BOOL), ('partial_dispatch', BOOL), ('control_accepted', BOOL)])
NETWORK = fields([('network_id', TEXT), ('bus_id', U32), ('interface', TEXT)])
RESPONDER = fields([('responder_id', U32), ('name', TEXT), ('bus_id', U32), ('request_can_id', U32), ('response_can_id', U32)])
GROUP = fields([('bus_id', U32), ('group_id', U32), ('request_can_id', U32), ('responders', vector(U32, 8))])
TRANSPORT = fields([('backend', TEXT), ('kernel_isotp', BOOL), ('tx_confirmation', TEXT), ('capability_detail', ('text', 1024))])
MCU_LIMITS = fields([(name, U32) for name in ('pdu_bytes', 'chunk_bytes', 'main_transfers', 'retained_pdu_bytes', 'retained_pdu_count', 'lease_tokens', 'max_read_wait_ms', 'max_lifetime_ms')])
CAPABILITIES = fields([('profile_id', TEXT), ('profile_revision', U32), ('ready', BOOL), ('kernel_isotp', BOOL), ('transport', TRANSPORT), ('networks', vector(NETWORK, 2)), ('responders', vector(RESPONDER, 8)), ('functional_groups', vector(GROUP, 2)), ('limits', MCU_LIMITS), ('errors', vector(fields([('name', TEXT), ('code', U32)])))])
MCU_STATS = fields([(name, U64) for name in ('tx_main_count', 'tx_maintenance_count', 'tx_frames', 'rx_frames', 'unknown_frames', 'discarded', 'active_transfers', 'leases', 'live_leases', 'network_start_attempts', 'idempotency_entries', 'transfer_idempotency_entries')])
FAULTS = fields([('network_ready_failures', U32), ('network_ready_delay_ms', U32), ('read_delay_after_chunks', optional(U32)), ('read_delay_ms', U32), ('corrupt_record', TEXT)])
MCU_METHODS = {
    'GetCapabilities': (1, (), CAPABILITIES),
    'GetNetworkState': (2, fields([('network_id', TEXT), ('acquire_id', optional(TEXT))]), fields([('network_id', TEXT), ('state', TEXT), ('server_generation', TEXT), ('profile_generation', U32), ('profile_revision', U32), ('network_epoch', U32), ('reason', TEXT), ('acquisition', optional(ACQUISITION))])),
    'AcquireNetwork': (3, fields([('network_id', TEXT), ('expected_profile_revision', U32), ('requested_lease_ms', U32), ('acquire_id', TEXT), ('attempt_no', U32)]), LEASE),
    'RenewNetwork': (4, fields([('lease_token', TOKEN), ('renew_id', TEXT), ('generation', GENERATION)]), LEASE),
    'ReleaseNetwork': (5, fields([('lease_token', optional(TOKEN)), ('acquire_id', optional(TEXT)), ('generation', GENERATION)]), fields([('released', BOOL), ('state', TEXT), ('transfer_holds_remaining', U32)])),
    'BeginTransfer': (6, fields([('operation_id', TEXT), ('expected_profile_revision', U32), ('addressing', TEXT), ('branches', vector(BRANCH, 2)), ('uds', BLOB), ('tx_budget_ms', U32), ('lifetime_ms', U32)]), TRANSFER),
    'ReadChunk': (7, fields([('transfer', SELECTOR), ('cursor', U64), ('max_wait_ms', U32)]), fields([('record', ('blob', 320)), ('state', TEXT)])),
    'AckRecords': (8, fields([('transfer', SELECTOR), ('through_sequence', U64)]), fields([('acked_through', U64), ('buffered_bytes', U64), ('pdu_count', U64)])),
    'GetTransfer': (9, SELECTOR, TRANSFER), 'CloseTransfer': (10, SELECTOR, TRANSFER),
    'CancelTransfer': (11, SELECTOR, TRANSFER),
    'SendMaintenance': (12, fields([('bus_id', U32), ('group_id', U32), ('lease_token', TOKEN), ('uds', BLOB)]), fields([('tx_monotonic_ns', U64)])),
    'GetStats': (13, (), MCU_STATS), 'ConfigureFaults': (14, FAULTS, fields([('configured', BOOL)])),
}


def put(out, kind, value):
    if isinstance(kind, str):
        out.number('B' if kind == BOOL else kind, value)
    elif kind and kind[0] == 'text':
        out.text(value, kind[1])
    elif kind and kind[0] == 'blob':
        out.blob(value, kind[1])
    elif kind and kind[0] == 'optional':
        out.number('B', value is not None)
        if value is not None:
            put(out, kind[1], value)
    elif kind and kind[0] == 'vector':
        if len(value) > kind[2]:
            raise ValueError('fixture collection exceeds bound')
        out.number('I', len(value))
        for item in value:
            put(out, kind[1], item)
    else:
        value = value or {}
        for name, field_kind in kind:
            default = None if field_kind and field_kind[0] == 'optional' else ('' if field_kind and field_kind[0] == 'text' else (b'' if field_kind and field_kind[0] == 'blob' else ([] if field_kind and field_kind[0] == 'vector' else ({} if not isinstance(field_kind, str) else 0))))
            put(out, field_kind, value.get(name, default))


def get(reader, kind):
    if isinstance(kind, str):
        return reader.boolean() if kind == BOOL else reader.number(kind)
    if kind and kind[0] == 'text':
        return reader.text(kind[1])
    if kind and kind[0] == 'blob':
        return reader.blob(kind[1])
    if kind and kind[0] == 'optional':
        return get(reader, kind[1]) if reader.boolean() else None
    if kind and kind[0] == 'vector':
        return [get(reader, kind[1]) for _ in range(reader.count(kind[2]))]
    result = {}
    for name, field_kind in kind:
        value = get(reader, field_kind)
        if value is not None:
            result[name] = value
    return result


ADA_ERRORS = 'OK INVALID_REQUEST UNKNOWN_TARGET UNSUPPORTED_OPERATION ACCESS_DENIED RESPONSE_TIMEOUT INVALID_RESPONSE CANCELLED CONFIGURATION_ERROR NETWORK_PREPARATION_FAILED SESSION_PREPARATION_FAILED BACKEND_UNAVAILABLE RESOURCE_EXHAUSTED REMOTE_ERROR ECU_NEGATIVE_RESPONSE PARTIAL_RESPONSE CLEANUP_FAILED REQUEST_ID_CONFLICT QUEUE_FULL QUEUE_TIMEOUT INTERRUPTED'.split()
REMOTE_ERRORS = 'OK INVALID_ARGUMENT ACCESS_DENIED UNAVAILABLE BUSY RESOURCE_EXHAUSTED UNKNOWN_CONTEXT CONTEXT_CLOSED API_DEADLINE_EXCEEDED DISPATCH_UNCERTAIN MCU_ERROR INTEGRITY_ERROR RESPONSE_TIMEOUT NO_DATA END_OF_STREAM INTERRUPTED TRANSPORT_ERROR CANCELLED BACKEND_UNAVAILABLE REMOTE_ERROR DIAGNOSTIC_ERROR'.split()
DIAG_ERRORS = 'OK INVALID_ARGUMENT ACCESS_DENIED API_DEADLINE_EXCEEDED BACKEND_UNAVAILABLE UNAVAILABLE REVISION_CONFLICT STORAGE_ERROR RESOURCE_EXHAUSTED OUTCOME_UNCERTAIN'.split()
SHORT_TEXT = ('text', 64)
DETAIL = ('text', 256)
UDS = ('blob', 4095)
ADDRESSING = {'UNSPECIFIED': 0, 'PHYSICAL': 1, 'FUNCTIONAL': 2}
ADA_PARTIAL = fields([('bus_id', U16), ('responder_id', U16), ('response_id', U32), ('expected_length', U32), ('received_length', U32), ('prefix', UDS), ('cause', SHORT_TEXT)])
ADA_RESPONSE = fields([('source_ecu', SHORT_TEXT), ('bus_id', U16), ('responder_id', U16), ('uds', UDS), ('response_kind', U8), ('validation_error', DETAIL)])
ADA_RESULT = fields([('request_id', SHORT_TEXT), ('error', U8), ('detail', DETAIL), ('responses', vector(ADA_RESPONSE, 6)), ('partial_data', vector(ADA_PARTIAL, 6)), ('suppressed', BOOL), ('cleanup_error', DETAIL)])
RAW_RESPONSE = fields([('bus_id', U16), ('responder_id', U16), ('response_id', U32), ('uds', UDS), ('rx_monotonic_ns', U64)])
REMOTE_PARTIAL = fields([('bus_id', U16), ('responder_id', U16), ('response_id', U32), ('expected_length', U32), ('received_length', U32), ('prefix', UDS), ('cause', U8)])
REMOTE_DISPATCH = fields([('bus_id', U16), ('code', U16), ('tx_monotonic_ns', U64), ('uncertain', BOOL), ('error', SHORT_TEXT), ('detail', DETAIL), ('status', SHORT_TEXT)])
REMOTE_RESULT = fields([('request_id', SHORT_TEXT), ('error', U8), ('detail', DETAIL), ('responses', vector(RAW_RESPONSE, 6)), ('partial_data', vector(REMOTE_PARTIAL, 6)), ('context_id', SHORT_TEXT), ('terminal', BOOL), ('receive_deadline', I64), ('dispatch_outcomes', vector(REMOTE_DISPATCH, 2)), ('transport_errors', vector(fields([('bus_id', U16), ('responder_id', U16), ('code', U16), ('rx_monotonic_ns', U64)]), 8)), ('cleanup_error', DETAIL), ('mcu_code', U16), ('mcu_error', SHORT_TEXT), ('suppressed', BOOL), ('did_lengths', vector(fields([('did', U16), ('length', U16)]), 8))])
DID_LENGTHS = vector(fields([('did', U16), ('length', U16)]), 8)
DIAG_RESULT = fields([('api_major', U16), ('request_id', SHORT_TEXT), ('error', U8), ('detail', DETAIL), ('source', SHORT_TEXT), ('fixture_revision', U64), ('live_revision', U64), ('did_lengths', DID_LENGTHS)])
DIAG_LIMITS = fields([(name, U32) for name in ('request_bytes', 'response_bytes', 'did_occurrences', 'dynamic_slots', 'dynamic_bytes', 'dynamic_ranges', 'captures_per_dtc', 'store_payload_bytes', 'store_file_bytes', 'recovery_files')])
LIVE = fields([('revision', U64), ('supply_voltage_mv', U16), ('boot_counter', U32), ('quality', U8)])
DIAG_CAPABILITIES = DIAG_RESULT + fields([('ready', BOOL), ('reason', DETAIL), ('recovery_backup', ('text', 128)), ('profile_id', SHORT_TEXT), ('limits', DIAG_LIMITS), ('live', LIVE)])


def dataset_put(out, value):
    out.number('H', value.get('schema_version', 1)); out.number('H', value.get('catalog_version', 1))
    out.number('Q', value.get('revision', 0))
    dtcs = value.get('dtcs', [])
    if len(dtcs) > 3:
        raise ValueError('DTC bound exceeded')
    out.number('I', len(dtcs))
    for dtc in dtcs:
        out.number('I', int(dtc['code'], 16)); out.number('B', dtc['status'])
        captures = dtc.get('captures', [])
        if len(captures) > 4:
            raise ValueError('capture bound exceeded')
        out.number('I', len(captures))
        for capture in captures:
            out.number('B', capture['number']); out.number('H', capture['catalog_version']); out.number('Q', capture['fixture_revision'])
            for did, length in [('0100', 2), ('0101', 4)]:
                raw = bytes.fromhex(capture['fields'][did])
                if len(raw) != length:
                    raise ValueError('capture field length mismatch')
                out.data.extend(raw)


def dataset_get(reader):
    result = {'schema_version': reader.number('H'), 'catalog_version': reader.number('H'), 'revision': reader.number('Q'), 'dtcs': []}
    for _ in range(reader.count(3)):
        dtc = {'code': f'{reader.number("I"):06X}', 'status': reader.number('B'), 'captures': []}
        for _ in range(reader.count(4)):
            capture = {'number': reader.number('B'), 'catalog_version': reader.number('H'), 'fixture_revision': reader.number('Q')}
            capture['fields'] = {'0100': reader.take(2).hex().upper(), '0101': reader.take(4).hex().upper()}
            dtc['captures'].append(capture)
        result['dtcs'].append(dtc)
    return result


def mcu_arguments(operation, request):
    args = dict(request.get('arguments', {}))
    if operation == 'ConfigureFaults':
        args = dict(args.get('faults', {}))
        args.setdefault('network_ready_delay_ms', 50)
    for name in ('expected_profile_revision', 'requested_lease_ms', 'attempt_no'):
        args.setdefault(name, 120000 if name == 'requested_lease_ms' else 1)
    args['generation'] = args
    args['transfer'] = args
    args['uds'] = bytes.fromhex(args.get('uds_hex', ''))
    args['branches'] = [{**branch, 'generation': branch} for branch in args.get('branches', [])]
    return args


def encode_request(service, request):
    """Return the native method ID and typed bytes; operation names stay in tests."""
    operation = request.get('operation', 'Execute')
    out = Writer()
    if service == 'tcu.mcu':
        method, args_schema, _ = MCU_METHODS[operation]
        put(out, MCU_CALL, request)
        put(out, args_schema, mcu_arguments(operation, request))
    elif service == 'tcu.ada':
        out.number('H', 2)
        method = {'Execute': 1, 'GetStats': 2}[operation]
        if method == 1:
            put(out, fields([('request_id', SHORT_TEXT), ('addressing', U8), ('target', SHORT_TEXT), ('uds', UDS), ('deadline', I64)]),
                {**request, 'addressing': ADDRESSING.get(request.get('addressing', ''), 0), 'uds': bytes.fromhex(request.get('uds_hex', '')), 'deadline': request.get('call_deadline_mono_ns', 0)})
        else:
            out.number('q', request.get('call_deadline_mono_ns', 0))
    elif service == 'tcu.remotediag':
        out.number('H', 2)
        method = {'Execute': 1, 'ContinueReceive': 2, 'Cancel': 3, 'Close': 4}[operation]
        out.text(request.get('request_id', ''))
        if method == 1:
            out.number('B', {'LOCAL': 1, 'EXTERNAL': 2}.get(request.get('route'), 0))
            out.number('B', ADDRESSING.get(request.get('addressing'), 0))
            out.blob(bytes.fromhex(request.get('uds_hex', '')), 4095)
            out.number('q', request.get('caller_deadline', request.get('call_deadline_mono_ns', 0)))
            out.number('q', request.get('receive_deadline', 0))
            out.number('B', 1 if request.get('timer_start') == 'LOCAL_DISPATCH' else 0)
            for field, default in [('receive_window_ms', 1000), ('tx_budget_ms', 1000), ('lifetime_ms', 15000), ('max_result_bytes', 24576), ('max_pdus', 6)]:
                out.number('I', request.get(field, default))
            out.text(request.get('expected_mcu_boot_id', '')); out.number('I', request.get('expected_profile_revision', 1))
            put(out, vector(fields([('bus_id', U16), ('network_id', SHORT_TEXT), ('lease_token', ('text', 128)), ('target_id', U16), ('group_id', U16)]), 2), request.get('branches', []))
            put(out, vector(fields([('bus_id', U16), ('responder_id', U16)]), 8), request.get('allowed_sources', []))
        else:
            out.text(request.get('context_id', ''))
            out.number('q', request.get('caller_deadline', request.get('call_deadline_mono_ns', 0)))
            if method == 2:
                out.number('q', request.get('receive_deadline', 0))
    elif service == 'tcu.diagnostic':
        method = {'Execute': 1, 'GetCapabilities': 2, 'GetState': 3, 'SetLiveFixture': 4, 'ReplaceDtcDataset': 5, 'ResetFixture': 6, 'ConfigureFaults': 7}[operation]
        out.number('B', 1); out.number('H', request.get('api_major', 1)); out.text(request.get('request_id', '')); out.number('q', request.get('call_deadline_mono_ns', 0))
        if method == 1:
            out.text(request.get('target', 'CURRENT_TCU')); out.number('B', ADDRESSING.get(request.get('addressing', 'PHYSICAL'), 0)); out.blob(bytes.fromhex(request.get('uds_hex', '')), 64)
        elif method == 4:
            out.number('Q', request.get('expected_live_revision', 0)); out.number('H', request.get('supply_voltage_mv', 12000)); out.number('I', request.get('boot_counter', 42)); out.number('B', {'GOOD': 1, 'NOT_READY': 2}[request.get('quality', 'GOOD')])
        elif method in (5, 6):
            out.number('Q', request.get('expected_revision', 0)); dataset_put(out, request.get('dataset', {}))
            if method == 6:
                out.number('B', bool(request.get('confirm_reinitialize', False)))
        elif method == 7:
            out.number('B', bool(request.get('fail_next_commit', False)))
    else:
        raise ValueError('unknown fixture service')
    return method, bytes(out.data)


def presentation(value):
    if isinstance(value, bytes):
        return value.hex().upper()
    if isinstance(value, list):
        return [presentation(item) for item in value]
    if isinstance(value, dict):
        aliases = {'uds': 'uds_hex', 'record': 'record_hex', 'prefix': 'prefix_hex'}
        return {aliases.get(name, name): presentation(item) for name, item in value.items()}
    return value


def decode_reply(service, operation, payload):
    reader = Reader(payload)
    if service == 'tcu.mcu':
        result = get(reader, fields([('rpc_id', TEXT), ('mcu_boot_id', TEXT), ('code', U32), ('error', TEXT), ('detail', DETAIL), ('result', optional(MCU_METHODS[operation][2]))]))
    elif service in ('tcu.ada', 'tcu.remotediag'):
        if reader.number('H') != 2:
            raise ValueError('unsupported service payload schema')
        if service == 'tcu.ada' and operation == 'GetStats':
            result = get(reader, fields([('error', U8), ('active', BOOL), ('queued', U32), ('dispatch_count', U64)]))
        else:
            result = get(reader, ADA_RESULT if service == 'tcu.ada' else REMOTE_RESULT)
        errors = ADA_ERRORS if service == 'tcu.ada' else REMOTE_ERRORS
        result['error'] = errors[result['error']]
        for response in result.get('responses', []):
            if 'response_kind' in response:
                response['response_kind'] = ['POSITIVE', 'NEGATIVE', 'PENDING', 'INVALID'][response['response_kind']]
        if service == 'tcu.remotediag':
            for partial in result['partial_data']:
                partial['cause'] = REMOTE_ERRORS[partial['cause']]
    elif service == 'tcu.diagnostic':
        if reader.number('B') != 1:
            raise ValueError('unsupported Diagnostic payload schema')
        result = get(reader, DIAG_CAPABILITIES if operation in ('GetCapabilities', 'GetState') else DIAG_RESULT)
        result['error'] = DIAG_ERRORS[result['error']]
        result['revision'] = result['fixture_revision']
        result['did_lengths'] = {f'{item["did"]:04X}': item['length'] for item in result['did_lengths']}
        if 'live' in result:
            result['live']['quality'] = {1: 'GOOD', 2: 'NOT_READY'}[result['live']['quality']]
        if operation == 'Execute':
            result['uds_hex'] = reader.blob(128).hex().upper()
            result['suppressed'] = reader.boolean()
            if result['suppressed']:
                result['uds_hex'] = None
        elif operation == 'GetState':
            result['dataset'] = dataset_get(reader)
    else:
        raise ValueError('unknown fixture service')
    reader.finish()
    return presentation(result)
