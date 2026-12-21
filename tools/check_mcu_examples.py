#!/usr/bin/env python3
"""Check document fixture consistency, not an MCU implementation or ISO conformance."""
import hashlib
import json
import struct
from pathlib import Path
root=Path(__file__).resolve().parents[1]
examples=root/'docs/swe1/examples'
c=json.loads((examples/'mcu-sim-1.json').read_text())
v=json.loads((examples/'mcu-api-vectors.json').read_text())
fmt=v['header_format']
assert struct.calcsize(fmt)==v['header_bytes']==64
assert len({(x['bus_id'],x['response_can_id']) for x in c['responders']})==len(c['responders'])
assert c['timers_ms']['max_main_lifetime']+c['timers_ms']['max_quarantine']==c['timers_ms']['max_transfer_pin']
for case in v['vectors']:
    pdu=bytes.fromhex(case['pdu_hex']); reconstructed=bytearray()
    for i,item in enumerate(case['records']):
        raw=bytes.fromhex(item['record_hex'])
        major,kind,flags,boot,transfer,seq,response,bus,source,offset,total,length,result,stamp=struct.unpack(fmt,raw[:64])
        assert (major,kind,transfer,response,bus,source,result)==(1,1,1,1,1,1,0)
        assert boot.hex().upper()==v['mcu_boot_hex'] and seq==i and stamp==1000000000
        assert offset==len(reconstructed)==item['offset'] and total==len(pdu)
        assert 1<=length<=256 and len(raw)==64+length and length==item['data_len']
        assert bool(flags&1)==(offset+length==total)==item['end_pdu'] and flags&~1==0
        assert raw[64:]==pdu[offset:offset+length]
        reconstructed.extend(raw[64:])
    assert reconstructed==pdu
    if 'sha256' in case: assert hashlib.sha256(pdu).hexdigest()==case['sha256']
assert len(v['vectors'][1]['records'])==16 and v['vectors'][1]['records'][-1]['data_len']==255
frames=[bytes.fromhex(x['data_hex']) for x in v['vin_can_frames']]
vin=frames[1][2:]+frames[3][1:]+frames[4][1:]
assert vin==bytes.fromhex(v['vectors'][0]['pdu_hex'])
assert (((frames[1][0]&15)<<8)|frames[1][1])==len(vin)==20
n_cf=(4095-6+6)//7
assert n_cf==585 and (n_cf+7)//8==74
assert (16&15)==0
print('PASS: config identity,64-byte record header,chunk offsets/reconstruction,VIN CAN example,4095-byte/FC arithmetic')
print('Document consistency only; no MCU/kernel/software execution or ISO certification')
