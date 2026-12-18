#!/usr/bin/env python3
"""Independent V2 suite; --long uses actual120s/300s wall-clock horizons."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import copy
import hashlib
import hmac
import importlib.util
import json
import os
from pathlib import Path
import socket
import struct
import sys
import tempfile
import time
import uuid
from check_diagnostic_v1 import V1Suite, IntegrationFailure, require, decode_record
ROOT=Path(__file__).resolve().parents[1]
HEADER=struct.Struct('!2sBBIQQIIQI')

def canonical(value):
    return json.dumps(value,sort_keys=True,separators=(',',':'),ensure_ascii=False)

class RawClient:
    """Independent44-byte native codec, not the production serializer."""
    def __init__(self,port,actor,registry):
        self.actor,self.credential=actor,registry[actor]
        self.socket=socket.create_connection(('127.0.0.1',port),timeout=6)
        self.socket.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        self.request,self.endpoint,self.services=0,0,{}
        name=('v2-raw-'+str(uuid.uuid4())).encode()
        reply=self.native(0,0,1,struct.pack('!IH',0x1f10,len(name))+name)
        require(reply['type']==2 and len(reply['payload'])==12,'native registration failed')
        self.endpoint,_=struct.unpack('!QI',reply['payload'])
    def close(self):
        self.socket.close()
    def receive_exact(self,count):
        data=bytearray()
        while len(data)<count:
            chunk=self.socket.recv(count-len(data))
            if not chunk:raise ConnectionError('native peer disconnected')
            data.extend(chunk)
        return bytes(data)
    def native(self,endpoint,service,operation,payload):
        self.request+=1
        self.socket.sendall(HEADER.pack(b'\xff\xfe',1,1,len(payload),self.endpoint,endpoint,service,operation,self.request,0)+payload)
        while True:
            magic,version,kind,size,source,destination,api,op,request,status=HEADER.unpack(self.receive_exact(44))
            require(magic==b'\xff\xfe' and version==1 and size<=1048532,'malformed native response')
            data=self.receive_exact(size)
            if kind==3:continue
            require(request==self.request and api==service and op==operation,'native correlation mismatch')
            return {'type':kind,'status':status,'source':source,'destination':destination,'payload':data}
    def resolve(self,name,api):
        if name not in self.services:
            data=name.encode();answer=self.native(0,0,2,struct.pack('!H',len(data))+data)
            require(answer['type']==2 and len(answer['payload'])==12,'native resolve failed')
            endpoint,found=struct.unpack('!QI',answer['payload']);require(found==api,'wrong resolved API')
            self.services[name]=endpoint
        return self.services[name]
    def envelope(self,name,api,args,timeout_ms=5000):
        endpoint=self.resolve(name,api)
        call={'version':1,'actor':self.actor,'caller':str(self.endpoint),'callee':str(endpoint),
              'service':name,'nonce':str(uuid.uuid4()),'expires':str(time.monotonic_ns()+timeout_ms*1000000),'args':args}
        call['mac']=hmac.new(bytes.fromhex(self.credential['key']),('request\n'+canonical(call)).encode(),hashlib.sha256).hexdigest().upper()
        return endpoint,canonical(call).encode()
    def send_envelope(self,endpoint,api,payload):
        return self.native(endpoint,api,1,payload)
    def call(self,name,api,args,timeout_ms=5000):
        endpoint,payload=self.envelope(name,api,args,timeout_ms)
        answer=self.send_envelope(endpoint,api,payload)
        require(answer['type']==2 and answer['status']==0,f'raw RPC native status={answer["status"]}')
        reply,request=json.loads(answer['payload']),json.loads(payload)
        require(reply['nonce']==request['nonce'],'response nonce mismatch')
        proof='response\n'+request['mac']+'\n'+canonical(reply['result'])
        expected=hmac.new(bytes.fromhex(self.credential['key']),proof.encode(),hashlib.sha256).hexdigest().upper()
        require(hmac.compare_digest(reply['mac'],expected),'response HMAC mismatch')
        return reply['result']


def dataset(revision=1):
    def capture(number):
        return {'number':number,'catalog_version':1,'fixture_revision':1,
                'fields':{'0100':'2EE0','0101':'0000002A'}}
    return {'schema_version':1,'catalog_version':1,'revision':revision,'dtcs':[
        {'code':'012345','status':9,'captures':[capture(1)]},
        {'code':'0ABCDE','status':8,'captures':[capture(2)]},
        {'code':'112233','status':1,'captures':[]}]}


class FixtureSimulator:
    """Actual CAN-frame producer for bounded quota/late-response fixtures."""
    @staticmethod
    def run(args):
        spec=importlib.util.spec_from_file_location('v2_reference_ecu',ROOT/'sourceCode/simulators/ecu_simulator.py')
        module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
        import threading
        class Burst(module.Simulator):
            def __init__(self):
                super().__init__(args.fixture_port,args.fixture_trace,'none')
                self.done=0;self.done_lock=threading.Lock();self.all_done=threading.Event()
            def receive(self,addr,bus,can_id,data):
                if args.fixture_ecu=='fc_silence' and data[0]>>4==1:return
                return super().receive(addr,bus,can_id,data)
            def respond(self,addr,bus,request_id,uds):
                responder,response_id=module.TARGETS[(bus,request_id)]
                if args.fixture_ecu=='count':
                    if responder==1:
                        for index in range(33):
                            self.tx_pdu(addr,bus,request_id,response_id,bytes([0x62,index]))
                            time.sleep(.001)
                elif args.fixture_ecu in ('bytes','descriptors'):
                    count=(11 if responder in (1,2) else 10) if args.fixture_ecu=='descriptors' else (6 if responder==1 else 5)
                    for index in range(count):
                        size=(2017 if responder==257 and index==count-1 else 2049) if args.fixture_ecu=='descriptors' else 4095
                        self.tx_pdu(addr,bus,request_id,response_id,bytes(i&255 for i in range(size)))
                    with self.done_lock:
                        self.done+=1
                        if self.done==3:self.all_done.set()
                    if responder==1 and self.all_done.wait(4):
                        if args.fixture_ecu=='bytes':self.tx_pdu(addr,bus,request_id,response_id,bytes(range(16)))
                        self.tx_pdu(addr,bus,request_id,response_id,b'\xAA')
                elif args.fixture_ecu=='late':
                    if responder==1:
                        until=time.monotonic()+3.0
                        while time.monotonic()<until:
                            self.tx_pdu(addr,bus,request_id,response_id,b'\x62\xF1\x90\xAA')
                            time.sleep(.035)
                elif args.fixture_ecu=='fc_silence':
                    pass
        Burst().run()


class V2Suite(V1Suite):
    def __init__(self,args,root):
        super().__init__(args,root)
        import secrets
        self.registry['diag']={'role':'SERVICE','instance':str(uuid.uuid4()),'key':secrets.token_hex(32).upper()}
        self.diag_state=root/'diagnostic-state'
        self.report=args.report
        self.started=time.monotonic_ns()
        self.raw_clients=[]

    def launch(self):
        super().launch()
        self.start_diag()

    def start_diag(self):
        self.local_process=self.start('local-diagnostic',[self.build/'diagnostic-service',self.port],
                                      'diag',{'TCU_DIAG_STATE_DIR':str(self.diag_state)})
        self.ready(self.local_process,'READY tcu.diagnostic ')

    def raw(self,actor):
        client=RawClient(self.port,actor,self.registry);self.raw_clients.append(client);return client

    def mcu_args(self,actor,operation,arguments=None,deadline_ms=1500):
        return {'api_major':1,'rpc_id':str(uuid.uuid4()),'caller_instance_id':self.registry[actor]['instance'],
                'expected_mcu_boot_id':self.boot,'operation':operation,'arguments':arguments or {},
                'call_deadline_mono_ns':str(time.monotonic_ns()+deadline_ms*1000000)}

    def rmcu(self,client,operation,arguments=None,deadline_ms=1500):
        return client.call('tcu.mcu',0x1201,self.mcu_args(client.actor,operation,arguments,deadline_ms),
                           min(60000,deadline_ms+1000))

    def local(self,operation='Execute',actor=None,uds='22F190',addressing='PHYSICAL',**fields):
        actor=actor or ('remote' if operation=='Execute' else 'admin')
        request={'api_major':1,'request_id':str(uuid.uuid4()),'operation':operation,
                 'call_deadline_mono_ns':str(time.monotonic_ns()+1500000000)}
        if operation=='Execute':request.update(target='CURRENT_TCU',addressing=addressing,uds_hex=uds)
        request.update(fields)
        return self.call(actor,'tcu.diagnostic',0x1301,request)

    def wire(self,uds,expected,addressing='PHYSICAL'):
        reply=self.local(uds=uds,addressing=addressing)
        require(reply.get('error')=='OK',f'local {uds}: {reply.get("error")}: {reply.get("detail")}')
        require(reply.get('source')=='CURRENT_TCU','local server source missing')
        if expected is None:
            require(reply.get('suppressed') is True and reply.get('uds_hex') is None,f'{uds}: expected suppression, got {reply}')
        else:
            require(reply.get('suppressed') is False and reply.get('uds_hex')==expected,
                    f'{uds}: expected {expected}, observed {reply.get("uds_hex")}')
        return reply

    def reset_local(self):
        state=self.local('GetState')
        revision=state.get('revision',0)
        reply=self.local('ResetFixture',expected_revision=revision,dataset=dataset(revision+1),
                         confirm_reinitialize=True)
        require(reply.get('error')=='OK',f'local reset: {reply.get("error")}: {reply.get("detail")}')
        return reply

    def local_catalog(self):
        self.reset_local();before=self.stats()
        vectors=[('22F190','62F19054435544454D4F30303030303030303031'),
                 ('22F189','62F18930302E30312E3030'),('2201000101','6201002EE001010000002A'),
                 ('220100DEAD0101','6201002EE001010000002A'),('22DEAD','7F2231'),
                 ('220100F300','7F2231'),('220100F304','6201002EE0'),
                 ('2201000100','6201002EE001002EE0'),('2201','7F2213'),
                 ('2201000100010001000100','7F2213')]
        for request,response in vectors:self.wire(request,response)
        through=self.diag('2201000101','CURRENT_TCU')
        self.require_error(through,'OK')
        require(self.responses(through)==[bytes.fromhex('6201002EE001010000002A')],'ADA multi-DID validation/data mismatch')
        require(through['responses'][0].get('source_ecu')=='CURRENT_TCU','ADA local source mismatch')
        after=self.stats()
        require(after['tx_main_count']==before['tx_main_count'] and after['network_start_attempts']==before['network_start_attempts'],
                'local requests touched CAN/partial network')
        return 'static/mixed/duplicate/unknown/undefined-DID golden bytes; real ADA->Remote->Diagnostic path and zero CAN/PN'

    def dynamic_dids(self):
        self.reset_local()
        sequence=[('2C01F30001000102','6C01F300'),('22F300','62F3002EE0'),
                  ('2C01F30001010104','6C01F300'),('22F300','62F3002EE00000002A'),
                  ('2C01F30001000002','7F2C31'),('22F300','62F3002EE00000002A'),
                  ('2C01F301F3000102','7F2C31'),('22F301','7F2231'),
                  ('2C03F300','6C03F300'),('2C03F300','6C03F300'),('22F300','7F2231'),
                  ('2C03F304','6C03F304'),('2C030100','7F2C31'),('2C03','6C03'),
                  ('2C02F300110001','7F2C12'),('2C01F300010001','7F2C13')]
        for request,response in sequence:self.wire(request,response)
        self.wire('2C01F303'+'01010104'*8,'6C01F303')
        expected='62F303'+'0000002A'*8
        self.wire('22F303',expected)
        self.wire('2C01F30301010104','7F2C31');self.wire('22F303',expected)
        self.wire('22F303F303F303F303','7F2214')
        self.wire('2C03','6C03')
        for request in ['2C01F30001000102','2C01F30001010104']:
            self.require_error(self.diag(request,'CURRENT_TCU'),'OK')
        local=self.diag('22F300','CURRENT_TCU');self.require_error(local,'OK')
        require(self.responses(local)==[bytes.fromhex('62F3002EE00000002A')],'ADA dynamic DID catalog validation failed')
        return 'define/append/rollback/namespace/clear, 8ranges/32bytes and128response bound; ADA validates dynamic bytes'

    def suppression(self):
        self.reset_local()
        for request,expected,addressing in [('99','7F9911','PHYSICAL'),('99',None,'FUNCTIONAL'),
                ('1904','7F1912','PHYSICAL'),('1904',None,'FUNCTIONAL'),
                ('1901','7F1913','FUNCTIONAL'),('1981FF',None,'PHYSICAL'),
                ('2C81F30001000102',None,'PHYSICAL'),('22F300','62F3002EE0','PHYSICAL'),
                ('2C82F300110001','7F2C12','PHYSICAL'),('2C82F300110001',None,'FUNCTIONAL')]:
            self.wire(request,expected,addressing)
        result=self.diag('1981FF','CURRENT_TCU')
        self.require_error(result,'OK');require(result.get('suppressed') and result.get('responses')==[],
                                               'ADA invented positive PDU for suppressed response')
        require(self.local(actor='tester').get('error')=='ACCESS_DENIED','TESTER bypassed local DIAG_BRIDGE boundary')
        require(self.local('SetLiveFixture',actor='remote',expected_live_revision=1,supply_voltage_mv=10000,boot_counter=42).get('error')=='ACCESS_DENIED',
                'DIAG_BRIDGE gained test-admin mutation authority')
        return 'SPRMIB operation+no positive PDU, functional NRC suppression, NRC13 retained, trusted role boundary'

    def live_quality(self):
        self.reset_local();state=self.local('GetState');revision=state['live']['revision']
        good=self.local('SetLiveFixture',expected_live_revision=revision,supply_voltage_mv=11000,boot_counter=99,quality='GOOD')
        require(good.get('error')=='OK','live update failed')
        self.wire('2201000101','6201002AF8010100000063')
        snapshot=self.local('GetState')['dataset']['dtcs'][0]['captures'][0]['fields']
        require(snapshot=={'0100':'2EE0','0101':'0000002A'},'live update changed stored capture')
        stale=self.local('SetLiveFixture',expected_live_revision=revision,supply_voltage_mv=1,boot_counter=1)
        require(stale.get('error')!='OK','stale live revision was applied')
        revision=self.local('GetState')['live']['revision']
        require(self.local('SetLiveFixture',expected_live_revision=revision,supply_voltage_mv=11000,boot_counter=99,quality='NOT_READY').get('error')=='OK','quality update failed')
        require(self.local(uds='220100').get('error')=='BACKEND_UNAVAILABLE','NOT_READY live provider fabricated data')
        self.wire('22F189','62F18930302E30312E3030');self.wire('2201','7F2213');self.wire('220100F300','7F2231')
        self.reset_local()
        return 'live CAS/quality, immutable captures, format/undefined-DID precedence before provider readiness'

    def dtc_persistence(self):
        self.reset_local()
        for uds,want in [('1901FF','590109010003'),('190101','590109010002'),('190108','590109010002'),
                         ('190100','590109010000'),('190180','590109010000'),
                         ('1902FF','590209012345090ABCDE0811223301'),('190201','5902090123450911223301'),
                         ('190208','590209012345090ABCDE08'),('190200','590209'),
                         ('1903','5903012345010ABCDE02')]:self.wire(uds,want)
        before=self.local('GetState');proposed=copy.deepcopy(before['dataset']);proposed['revision']=before['revision']+1
        proposed['dtcs'][0]['status']=0
        update=self.local('ReplaceDtcDataset',expected_revision=before['revision'],dataset=proposed)
        require(update.get('error')=='OK','durable status update failed')
        self.wire('1901FF','590109010002');self.wire('1903','5903012345010ABCDE02')
        changed=copy.deepcopy(proposed);changed['revision']+=1;changed['dtcs'][0]['captures'][0]['fields']['0100']='0001'
        require(self.local('ReplaceDtcDataset',expected_revision=proposed['revision'],dataset=changed).get('error')!='OK','same-key capture mutation accepted')
        require(self.local('ReplaceDtcDataset',expected_revision=before['revision'],dataset=proposed).get('error')=='REVISION_CONFLICT','stale DTC revision accepted')
        self.local('ConfigureFaults',fail_next_commit=True)
        failed=copy.deepcopy(proposed);failed['revision']+=1;failed['dtcs'][1]['status']=0
        require(self.local('ReplaceDtcDataset',expected_revision=proposed['revision'],dataset=failed).get('error')=='STORAGE_ERROR','injected commit did not fail')
        require(self.local('GetState')['dataset']==proposed,'failed commit changed visible dataset')
        self.wire('2C01F30001000102','6C01F300')
        require(self.stop(self.local_process)==0,'local process did not shut down gracefully')
        self.start_diag()
        require(self.local('GetState')['dataset']==proposed,'restart reseeded valid persistent DTC dataset')
        self.wire('22F300','7F2231');self.wire('220100','6201002EE0')
        return 'DTC golden masks/snapshot IDs; CAS/immutable capture/commit rollback; restart persists dataset, clears dynamic RAM'

    def corrupt_store(self):
        self.reset_local();require(self.stop(self.local_process)==0,'local stop failed')
        store=self.diag_state/'diagnostic.sqlite';store.write_bytes(b'CORRUPT V2 FIXTURE\n')
        self.start_diag();state=self.local('GetState')
        require(state.get('ready') is False and store.read_bytes()==b'CORRUPT V2 FIXTURE\n','corrupt store was silently reseeded')
        require(self.local(uds='1901FF').get('error')=='BACKEND_UNAVAILABLE','corrupt store produced DTC data')
        self.wire('1901','7F1913');self.wire('22F189','62F18930302E30312E3030')
        recovery=self.local('ResetFixture',expected_revision=0,dataset=dataset(1),confirm_reinitialize=True)
        require(recovery.get('error')=='OK','explicit corrupt-store recovery failed')
        require(list(self.diag_state.glob('*corrupt*')) or self.local('GetState').get('recovery_backup'), 'corrupt-store recovery did not retain forensic backup')
        self.wire('1901FF','590109010003')
        return 'corrupt existing bytes preserved/typed unavailable, malformed NRC precedence, explicit confirmed recovery'

    def replay_auth(self):
        self.configure();client=self.raw('ada');before=self.stats()
        arguments={'network_id':'PN_CAN_1','acquire_id':str(uuid.uuid4()),'attempt_no':1,'expected_profile_revision':1,'requested_lease_ms':120000}
        req=self.mcu_args('ada','AcquireNetwork',arguments,2500)
        endpoint,payload=client.envelope('tcu.mcu',0x1201,req)
        first=client.send_envelope(endpoint,0x1201,payload)
        require(first['type']==2 and first['status']==0,'first signed mutation rejected')
        decoded=json.loads(first['payload'])['result'];lease=self.ok(decoded)
        after=self.stats();replay=client.send_envelope(endpoint,0x1201,payload)
        require(replay['status']==6,'same signed nonce/native new request ID accepted')
        forged=json.loads(payload);forged['nonce']=str(uuid.uuid4());forged['args']['arguments']['network_id']='PN_CAN_2'
        tamper=client.send_envelope(endpoint,0x1201,canonical(forged).encode())
        require(tamper['status']==6,'payload tamper was accepted')
        require(self.stats()['leases']==after['leases'] and after['leases']==before['leases']+1,'replay/tamper changed lease count')
        self.ok(self.rmcu(client,'ReleaseNetwork',{'lease_token':lease['lease_token']}));client.close()
        return 'raw independent native codec/HMAC: first mutation once, exact wire replay and payload tamper denied'

    def raw_acquire(self,client,network='PN_CAN_1'):
        args={'network_id':network,'acquire_id':str(uuid.uuid4()),'attempt_no':1,'expected_profile_revision':1,'requested_lease_ms':120000}
        return args,self.ok(self.rmcu(client,'AcquireNetwork',args,2500))

    def begin_raw(self,client,lease,uds='3E80',operation=None,lifetime=10000,branches=None,addressing='PHYSICAL'):
        args={'operation_id':operation or str(uuid.uuid4()),'expected_profile_revision':1,'addressing':addressing,
              'branches':branches or [{'bus_id':1,'network_id':'PN_CAN_1','lease_token':lease['lease_token'],'target_id':1}],
              'uds_hex':uds,'tx_budget_ms':1000,'lifetime_ms':lifetime}
        return args,self.rmcu(client,'BeginTransfer',args,4000)

    def handle_args(self,handle,**kwargs):
        return {'transfer_handle':handle,**kwargs}

    def control_retention(self):
        self.configure();self.set_simulator('silence');ada=self.raw('ada');remote=self.raw('remote')
        _,lease=self.raw_acquire(ada);_,begin=self.begin_raw(remote,lease)
        handle=self.ok(begin)['transfer_handle'];blocked=self.raw('remote')
        try:
            with ThreadPoolExecutor(max_workers=1) as pool:
                pending=pool.submit(self.rmcu,blocked,'ReadChunk',self.handle_args(handle,cursor='0',max_wait_ms=1000),1500)
                time.sleep(.04);require(not pending.done(),'read not pending before control test')
                start=time.monotonic();view=self.ok(self.rmcu(remote,'GetTransfer',self.handle_args(handle),100));query_ms=(time.monotonic()-start)*1000
                start=time.monotonic();cancel=self.ok(self.rmcu(remote,'CancelTransfer',self.handle_args(handle),100));cancel_ms=(time.monotonic()-start)*1000
                require(query_ms<=100 and cancel_ms<=100,f'control exceeded100ms: query={query_ms:.2f}, cancel={cancel_ms:.2f}')
                record=decode_record(self.ok(pending.result(timeout=1))['record_hex'])
                require(record.record_type==3 and record.result_code==31,'cancel did not wake pending read with terminal')
            terminal=cancel['terminal_mono_ns'];stamp=time.monotonic()
            time.sleep(.25)
            require(self.ok(self.rmcu(remote,'CancelTransfer',self.handle_args(handle)))['terminal_mono_ns']==terminal,'duplicate cancel reset terminal time')
            time.sleep(max(0,4.7-(time.monotonic()-stamp)))
            retained=self.rmcu(remote,'ReadChunk',self.handle_args(handle,cursor='0',max_wait_ms=0))
            require(retained.get('code')==0,'terminal retention expired before5s')
            require(decode_record(retained['result']['record_hex']).raw==record.raw,'terminal replay changed timestamp/cause')
            time.sleep(max(0,5.12-(time.monotonic()-stamp)))
            require(self.rmcu(remote,'ReadChunk',self.handle_args(handle,cursor='0',max_wait_ms=0)).get('code')==32,'terminal retention extended beyond5s')
            return f'pending read/control query{query_ms:.2f}ms cancel{cancel_ms:.2f}ms; immutable terminal; actual5s retention'
        finally:
            self.rmcu(remote,'CloseTransfer',self.handle_args(handle));self.rmcu(ada,'ReleaseNetwork',{'lease_token':lease['lease_token']})
            blocked.close();remote.close();ada.close();self.set_simulator('none')

    def fixture(self,mode):
        self.stop(self.sim)
        self.sim=self.start('v2-ecu-'+mode,[sys.executable,Path(__file__).resolve(),'--fixture-ecu',mode,
              '--fixture-port',self.sim_port,'--fixture-trace',self.trace])
        self.ready(self.sim,'READY ecu-simulator ');self.sim_fault='v2-'+mode

    def quota(self,byte_limit=False,descriptors=False):
        self.configure();self.fixture('descriptors' if descriptors else 'bytes' if byte_limit else 'count')
        ada=self.raw('ada');remote=self.raw('remote');leases=[]
        try:
            _,lease=self.raw_acquire(ada);leases.append(lease)
            branches=None
            if byte_limit:
                _,second=self.raw_acquire(ada,'PN_CAN_2');leases.append(second)
                branches=[{'bus_id':i+1,'network_id':f'PN_CAN_{i+1}','lease_token':value['lease_token'],'group_id':1} for i,value in enumerate(leases)]
            _,reply=self.begin_raw(remote,lease,uds='22F190',lifetime=30000,branches=branches,
                                   addressing='FUNCTIONAL' if byte_limit else 'PHYSICAL')
            handle=self.ok(reply)['transfer_handle'];deadline=time.monotonic()+(28 if byte_limit else 4)
            first=None
            while time.monotonic()<deadline:
                view=self.ok(self.rmcu(remote,'GetTransfer',self.handle_args(handle)))
                if view['next_sequence']!='0' and first is None:
                    value=self.rmcu(remote,'ReadChunk',self.handle_args(handle,cursor='0',max_wait_ms=0))
                    if value.get('code')==0:first=decode_record(value['result']['record_hex'])
                if view.get('state')=='TERMINAL_RETAINED':break
                time.sleep(.03)
            require(view.get('terminal_code')==26,f'quota did not terminate RX_BUFFER_FULL: {view}')
            expected_bytes,expected_pdus=(65536,32 if descriptors else 17) if byte_limit else (64,32)
            require(view.get('buffered_bytes')==expected_bytes and view.get('pdu_count')==expected_pdus,'whole-PDU reserve/count was violated')
            require(view.get('terminal_records_emitted')==1 and view.get('data_records',999)<=287,'reserved terminal/data descriptor bounds invalid')
            records=[]
            for cursor in range(int(view['next_sequence'])):
                value=self.ok(self.rmcu(remote,'ReadChunk',self.handle_args(handle,cursor=str(cursor),max_wait_ms=0)))
                records.append(decode_record(value['record_hex']))
            require(first is not None and records[0].raw==first.raw,'unseen/unacked first data overwritten')
            require(sum(len(record.data) for record in records if record.record_type==1)==expected_bytes,'retained DATA byte count differs')
            pdus={}
            for record in records:
                if record.record_type!=1:continue
                key=(record.response_id,record.bus_id,record.responder_id)
                assembled=pdus.setdefault(key,bytearray())
                require(record.offset==len(assembled),'quota stream lost contiguous PDU data')
                assembled.extend(record.data)
                require(not record.end_pdu or len(assembled)==record.total_length,'quota stream ended incomplete PDU')
            require(len(pdus)==expected_pdus,'quota result contains unexpected PDU identity count')
            if descriptors:
                pattern=bytes(index&255 for index in range(2049))
                short=bytes(index&255 for index in range(2017))
                require(sum(bytes(value)==pattern for value in pdus.values())==31 and sum(bytes(value)==short for value in pdus.values())==1,
                        'maximum reachable descriptor payload bytes corrupt')
                require(view.get('data_records')==287,'did not reach exact mathematical maximum287DATA descriptors')
            elif byte_limit:
                pattern=bytes(index&255 for index in range(4095))
                require(sum(bytes(value)==pattern for value in pdus.values())==16,'retained large-PDU bytes corrupted')
                require(sum(bytes(value)==bytes(range(16)) for value in pdus.values())==1,'exact64KiB boundary PDU missing/corrupt')
            else:
                require([bytes(value) for value in pdus.values()]==[bytes([0x62,index]) for index in range(32)],
                        'count quota overwrote/reordered unseen PDU bytes')
            require(sum(record.record_type==3 for record in records)==1,'terminal record was not independently reserved')
            require(records[-1].result_code==26,'reserved terminal lost quota cause')
            self.rmcu(remote,'CloseTransfer',self.handle_args(handle))
            return f'actual CAN frames: {expected_pdus}PDUs/{expected_bytes}bytes retained; next whole PDU rejected, terminal reserved, no overwrite'
        finally:
            for lease in leases:self.rmcu(ada,'ReleaseNetwork',{'lease_token':lease['lease_token']})
            remote.close();ada.close();self.set_simulator('none')

    def network_capacity(self):
        self.stop(self.mcu_process);self.start_mcu();self.capabilities()
        ada=self.raw('ada');leases=[]
        try:
            for _ in range(64):
                _,lease=self.raw_acquire(ada);leases.append(lease)
            args={'network_id':'PN_CAN_1','acquire_id':str(uuid.uuid4()),'attempt_no':1,
                  'expected_profile_revision':1,'requested_lease_ms':120000}
            require(self.rmcu(ada,'AcquireNetwork',args,2500).get('code')==6,'65th global lease admitted')
            require(self.stats()['leases']==64,'live lease ceiling count mismatch')
            for lease in leases:self.ok(self.rmcu(ada,'ReleaseNetwork',{'lease_token':lease['lease_token']}))
            require(self.stats()['leases']==0,'released leases remained active')
            last=None
            for _ in range(self.stats()['idempotency_entries'],1024):
                last={'acquire_id':str(uuid.uuid4()),'network_id':'PN_CAN_1'}
                self.ok(self.rmcu(ada,'ReleaseNetwork',last))
            require(self.stats()['idempotency_entries']==1024,'network cache did not retain1024 entries')
            require(self.rmcu(ada,'ReleaseNetwork',{'acquire_id':str(uuid.uuid4()),'network_id':'PN_CAN_1'}).get('code')==6,
                    '1025th network ID admitted')
            self.ok(self.rmcu(ada,'ReleaseNetwork',last))
            require(self.stats()['idempotency_entries']==1024 and self.stats()['leases']==0,'cache replay/overflow mutated capacity or lease demand')
            return '64global leases/65th rejection, zero afterrelease;1024network tombstones/1025th rejection/idempotent retained replay'
        finally:
            ada.close();self.stop(self.mcu_process);self.start_mcu();self.capabilities()

    def guard_quarantine(self):
        self.configure();self.set_simulator('silence');ada=self.raw('ada');remote=self.raw('remote')
        _,lease=self.raw_acquire(ada)
        try:
            _,begin=self.begin_raw(remote,lease);handle=self.ok(begin)['transfer_handle']
            self.ok(self.rmcu(remote,'CloseTransfer',self.handle_args(handle)))
            _,early=self.begin_raw(remote,lease)
            require(early.get('code')==33,'channel reused before200ms quiet guard')
            time.sleep(.23);_,next_reply=self.begin_raw(remote,lease);handle=self.ok(next_reply)['transfer_handle']
            self.ok(self.rmcu(remote,'CloseTransfer',self.handle_args(handle)));time.sleep(.23)
            self.fixture('late');_,reply=self.begin_raw(remote,lease,uds='22F190');handle=self.ok(reply)['transfer_handle']
            time.sleep(.07);self.ok(self.rmcu(remote,'CloseTransfer',self.handle_args(handle)))
            until=time.monotonic()+2.4
            while time.monotonic()<until:
                state=self.ok(self.rmcu(ada,'GetNetworkState',{'network_id':'PN_CAN_1'}))
                if state.get('reason')=='CHANNEL_QUARANTINED':break
                time.sleep(.03)
            require(state.get('state')=='FAULT' and state.get('reason')=='CHANNEL_QUARANTINED','continuous late frames did not quarantine within2s')
            return 'early reuse denied,200ms quiet allows reuse, continuous actual late SFs force quarantine at2s'
        finally:
            remote.close();ada.close();self.set_simulator('none')
            self.stop(self.mcu_process);self.start_mcu();self.capabilities()

    def disconnect(self):
        self.configure();self.set_simulator('silence');ada=self.raw('ada');remote=self.raw('remote')
        _,lease=self.raw_acquire(ada);_,reply=self.begin_raw(remote,lease,lifetime=15000)
        handle=self.ok(reply)['transfer_handle'];remote.close();start=time.monotonic()
        while time.monotonic()-start<5.4:
            count=self.stats()['active_transfers']
            if time.monotonic()-start<4.6:require(count==1,'owner disconnect cancelled before5s grace')
            if time.monotonic()-start>=5.15:break
            time.sleep(.1)
        observer=self.raw('remote');view=self.ok(self.rmcu(observer,'GetTransfer',self.handle_args(handle)))
        require(view.get('state')=='TERMINAL_RETAINED' and view.get('terminal_code')==31,'peer loss did not cancel after5s grace')
        self.rmcu(observer,'CloseTransfer',self.handle_args(handle));time.sleep(.23)
        _,short=self.begin_raw(observer,lease,lifetime=250)
        handle=self.ok(short)['transfer_handle'];start=time.monotonic();time.sleep(.31)
        terminal=self.ok(self.rmcu(observer,'GetTransfer',self.handle_args(handle)))
        require(terminal.get('terminal_code')==30,'hard lifetime did not expire independently')
        self.rmcu(observer,'CloseTransfer',self.handle_args(handle));self.rmcu(ada,'ReleaseNetwork',{'lease_token':lease['lease_token']})
        observer.close();ada.close();self.set_simulator('none')
        return 'actual5s disconnected-owner grace then cancellation; independent250ms hard transfer expiry'

    def ada_shutdown(self):
        self.configure();self.set_simulator('none')
        baseline=sum(item['direction']=='ECU_TX' and bytes.fromhex(item['data'])[0]>>4==2 for item in self.frames())
        with ThreadPoolExecutor(max_workers=1) as pool:
            pending=pool.submit(self.diag,'22F1A0')
            until=time.monotonic()+2
            observed=0
            while time.monotonic()<until:
                observed=sum(item['direction']=='ECU_TX' and bytes.fromhex(item['data'])[0]>>4==2 for item in self.frames())-baseline
                if observed>=8:break
                time.sleep(.01)
            require(8<=observed<585 and not pending.done(),'ADA shutdown fixture did not catch long RX before Execute reply')
            started=time.monotonic();code=self.stop(self.ada);elapsed=(time.monotonic()-started)*1000
            require(code==0 and elapsed<=5000,f'ADA shutdown exit={code}, elapsed={elapsed:.2f}ms')
            try:
                reply=pending.result(timeout=2)
            except IntegrationFailure as error:
                require('transport failed rc=' in str(error),'ADA pending request failed for unrelated assertion')
                outcome='transport disconnected'
            else:
                require(reply.get('error') in ('CANCELLED','BACKEND_UNAVAILABLE','RESPONSE_TIMEOUT','REMOTE_ERROR'),
                        'ADA active-RX shutdown reported successful/invalid final response')
                outcome=reply.get('error')
        until=time.monotonic()+1.2
        while time.monotonic()<until:
            state=self.stats()
            if state.get('active_transfers')==0 and state.get('leases')==0:break
            time.sleep(.03)
        require(state.get('active_transfers')==0 and state.get('leases')==0,'ADA cancellation-before-context leaked MCU transfer/lease')
        self.ada=self.start('ada-restarted',[self.build/'ada-service',self.port],'ada')
        self.ready(self.ada,'READY tcu.ada ')
        return f'actual long RX/{observed}CF before context reply; ADAexit0/{elapsed:.2f}ms, {outcome}, MCU active/leases0'

    def tx_shutdown(self):
        self.configure();self.fixture('fc_silence')
        ada=self.raw('ada');control=self.raw('remote');sender=self.raw('remote')
        _,lease=self.raw_acquire(ada)
        operation=str(uuid.uuid4())
        try:
            with ThreadPoolExecutor(max_workers=1) as pool:
                pending=pool.submit(self.begin_raw,sender,lease,bytes(range(64)).hex().upper(),operation,10000)
                until=time.monotonic()+.7
                view=None
                while time.monotonic()<until:
                    result=self.rmcu(control,'GetTransfer',{'operation_id':operation},100)
                    if result.get('code')==0:
                        view=result['result'];break
                    time.sleep(.005)
                require(view is not None and not pending.done(),'long outgoing PDU did not block waiting for FC')
                frames=self.frames()
                require(any(item['direction']=='MCU_TX' and bytes.fromhex(item['data'])[0]>>4==1 for item in frames),
                        'no actual outgoing FirstFrame before shutdown')
                start=time.monotonic();exitcode=self.stop(self.mcu_process);elapsed=(time.monotonic()-start)*1000
                require(exitcode==0,'MCU active-TX shutdown did not complete graceful destructor path')
                try:
                    _,reply=pending.result(timeout=2)
                except (ConnectionError,OSError,IntegrationFailure) as error:
                    if isinstance(error,IntegrationFailure):
                        require('raw RPC native status=' in str(error),'pending Begin failed for unrelated protocol assertion')
                    outcome='transport disconnected'
                else:
                    require(reply.get('code') in (4,31),'active-TX shutdown falsely reported successful Begin')
                    outcome=reply.get('error')
            return f'actual outgoing64-byte FF/no-FC; pending Begin interrupted, MCUexit0/{elapsed:.2f}ms, outcome={outcome}'
        finally:
            control.close();sender.close();ada.close()
            if self.mcu_process['process'].poll() is None:self.stop(self.mcu_process)
            self.set_simulator('none');self.start_mcu();self.capabilities()

    def shutdown(self):
        # Parent case is a real active long-RX/pending Read fixture and requires exit0.
        return super().shutdown_case()

    def write_report(self,progress=None):
        if not self.report:return
        data={'profile':'DIAGNOSTIC-V2 + SIMCAN-USERSPACE-V1','started_mono_ns':str(self.started),
              'updated_mono_ns':str(time.monotonic_ns()),'long_enabled':self.args.long,
              'results':self.results,'credentials':'ephemeral environment only; no keys/tokens included'}
        if progress:data['progress']=progress
        self.report.parent.mkdir(parents=True,exist_ok=True)
        temporary=self.report.with_suffix('.tmp');temporary.write_text(json.dumps(data,indent=2)+'\n');temporary.replace(self.report)

    def long_expiry(self):
        # Isolation: preceding cases deliberately retain safe idempotency rows.
        self.stop(self.mcu_process);self.start_mcu();self.capabilities()
        self.configure();self.set_simulator('none');ada=self.raw('ada');remote=self.raw('remote')
        # A released token remains charged while its own accepted transfer holds
        # it, then loses the hold only after close+quiet guard.
        held_args,held_lease=self.raw_acquire(ada)
        _,held_begin=self.begin_raw(remote,held_lease,lifetime=1000)
        held_handle=self.ok(held_begin)['transfer_handle']
        released=self.ok(self.rmcu(ada,'ReleaseNetwork',{'lease_token':held_lease['lease_token']}))
        require(released.get('transfer_holds_remaining')==1 and self.stats()['leases']==1,
                'released lease lost its own live transfer hold/capacity charge')
        self.ok(self.rmcu(remote,'CloseTransfer',self.handle_args(held_handle)))
        require(not self.ok(self.rmcu(remote,'GetTransfer',self.handle_args(held_handle))).get('pins_released'),
                'close bypassed required quiet guard')
        time.sleep(.23)
        require(self.stats()['leases']==0,'own lease hold did not release after quiet guard')
        expire_args,expire_lease=self.raw_acquire(ada,'PN_CAN_2');expire_start=time.monotonic()
        # This row really has network=PN_CAN_1. An unknown-ID cancellation has
        # no bound network and would not reproduce the former global-reset bug.
        cancelled_args,cancelled_lease=self.raw_acquire(ada)
        self.ok(self.rmcu(ada,'ReleaseNetwork',{'lease_token':cancelled_lease['lease_token']}))
        cancelled_start=time.monotonic()
        _,main_lease=self.raw_acquire(ada);renew_at=time.monotonic()+70
        first_args=first_handle=None;first_closed=0;last_progress=0
        expired_checked=False;cancel_replayed=False;expired_released=False
        initial_ids=self.stats()['transfer_idempotency_entries']
        fill_count=1024-initial_ids
        before=self.stats()['tx_main_count']
        def maintain(label):
            nonlocal renew_at,last_progress,expired_checked,cancel_replayed,expired_released
            now=time.monotonic()
            if now>=renew_at:
                self.ok(self.rmcu(ada,'RenewNetwork',{'lease_token':main_lease['lease_token'],'renew_id':str(uuid.uuid4())}));renew_at=now+70
            if now-cancelled_start>=20 and not cancel_replayed:
                self.ok(self.rmcu(ada,'ReleaseNetwork',{'lease_token':cancelled_lease['lease_token']}))
                cancel_replayed=True
            if now-expire_start>=120.15 and not expired_checked:
                result=self.rmcu(ada,'RenewNetwork',{'lease_token':expire_lease['lease_token'],'renew_id':str(uuid.uuid4())})
                require(result.get('code')==13,'120s lease did not expire or was implicitly revived');expired_checked=True
            if now-expire_start>=140.15 and not expired_released:
                self.ok(self.rmcu(ada,'ReleaseNetwork',{'lease_token':expire_lease['lease_token']}))
                expired_released=True
            if now-last_progress>=20:
                progress={'phase':label,'elapsed_seconds':round(now-expire_start,1),
                          'lease_expiry_verified':expired_checked,'release_replay_sent':cancel_replayed,
                          'expired_lease_first_release_sent':expired_released}
                print('INFO DV2-LONG '+canonical(progress),flush=True);self.write_report(progress);last_progress=now
        try:
            for index in range(fill_count):
                maintain(f'fill-Begin-{index+initial_ids}/1024')
                args,reply=self.begin_raw(remote,main_lease,lifetime=1000)
                handle=self.ok(reply,'long Begin')['transfer_handle']
                self.ok(self.rmcu(remote,'CloseTransfer',self.handle_args(handle)))
                if index==0:first_args,first_handle,first_closed=args,handle,time.monotonic()
                time.sleep(.22)
            require(self.stats()['transfer_idempotency_entries']==1024,'Begin table did not retain1024 IDs')
            _,overflow=self.begin_raw(remote,main_lease,lifetime=1000)
            require(overflow.get('code')==6,'1025th Begin admitted before safe eviction')
            count=self.stats()['tx_main_count']
            replay=self.ok(self.rmcu(remote,'BeginTransfer',first_args,4000))
            require(replay.get('replayed') and replay['transfer_handle']==first_handle,'retained Begin ID not idempotent at capacity')
            require(self.stats()['tx_main_count']==count and count-before==fill_count,'Begin replay/quota changed main TX count')
            while time.monotonic()-first_closed<300.35:
                maintain('wait-Begin-tombstone300s');time.sleep(.5)
            # Caller IDs are unique even after server-cache eviction. Query old
            # IDs to observe eviction, then use fresh IDs to test freed capacity.
            old=self.rmcu(remote,'GetTransfer',{'operation_id':first_args['operation_id']})
            require(old.get('code')==19,'Begin tombstone did not expire after300s')
            for acquisition in (cancelled_args,held_args):
                query=self.ok(self.rmcu(ada,'GetNetworkState',{'network_id':'PN_CAN_1','acquire_id':acquisition['acquire_id']}))
                require('acquisition' not in query,'unrelated same-network transfers or duplicate Release extended acquisition tombstone')
            _,renewed=self.begin_raw(remote,main_lease,lifetime=1000)
            handle=self.ok(renewed)['transfer_handle']
            require(handle!=first_handle,'new unique operation reused old handle')
            self.rmcu(remote,'CloseTransfer',self.handle_args(handle))
            self.rmcu(ada,'ReleaseNetwork',{'lease_token':main_lease['lease_token']})
            while time.monotonic()-expire_start<420.5:
                now=time.monotonic()
                if now-last_progress>=20:
                    progress={'phase':'wait-expired-acquisition-tombstone300s','elapsed_seconds':round(now-expire_start,1),
                              'lease_expiry_verified':expired_checked,'begin_eviction_verified':True,
                              'same_network_release_eviction_verified':True}
                    print('INFO DV2-LONG '+canonical(progress),flush=True);self.write_report(progress);last_progress=now
                time.sleep(.5)
            expired=self.ok(self.rmcu(ada,'GetNetworkState',{'network_id':'PN_CAN_2','acquire_id':expire_args['acquire_id']}))
            require('acquisition' not in expired,'expired acquisition tombstone did not evict after120+300s')
            old_token=self.rmcu(ada,'RenewNetwork',{'lease_token':expire_lease['lease_token'],'renew_id':str(uuid.uuid4())})
            require(old_token.get('code')==14,'evicted old token unexpectedly remained usable')
            _,fresh=self.raw_acquire(ada,'PN_CAN_2')
            require(fresh['lease_token']!=expire_lease['lease_token'],'new unique acquisition resurrected old token')
            self.rmcu(ada,'ReleaseNetwork',{'lease_token':fresh['lease_token']})
            return (f'actual{time.monotonic()-expire_start:.1f}s:120s expiry;1024Begin/1025reject/noTX replay;'
                    '300s Begin/cancelled/held acquisition eviction, duplicateRelease+unrelatedPN1 traffic cannot extend;'
                    'firstReleaseafterexpiry140s preserves120s anchor;420s eviction/oldtoken rejected/new unique IDs')
        finally:
            remote.close();ada.close()

    def execute(self):
        self.launch()
        actions=[('DV2-LOCAL-22',self.local_catalog),('DV2-DYNAMIC',self.dynamic_dids),
                 ('DV2-SUPPRESS',self.suppression),('DV2-QUALITY',self.live_quality),
                 ('DV2-DTC',self.dtc_persistence),('DV2-CORRUPT',self.corrupt_store),
                 ('DV2-REPLAY',self.replay_auth),('DV2-RETENTION',self.control_retention),
                 ('DV2-QUOTA-COUNT',lambda:self.quota(False)),('DV2-QUOTA-BYTES',lambda:self.quota(True)),
                 ('DV2-QUOTA-DESCRIPTORS',lambda:self.quota(True,True)),
                 ('DV2-NET-CAPACITY',self.network_capacity),('DV2-GUARD',self.guard_quarantine),('DV2-DISCONNECT',self.disconnect),
                 ('DV2-ADA-SHUTDOWN',self.ada_shutdown),('DV2-TX-SHUTDOWN',self.tx_shutdown),('DV2-LONG',self.long_expiry),('DV2-SHUTDOWN',self.shutdown)]
        requested={part.strip() for value in self.args.only for part in value.split(',') if part.strip()}
        available={name for name,_ in actions};require(not requested-available,f'unknown cases {requested-available}')
        for name,action in actions:
            if requested and name not in requested:continue
            if name=='DV2-LONG' and not self.args.long:continue
            if not self.run_case(name,action) and self.args.fail_fast:break
            self.write_report()
        seen={item['id'] for item in self.results}
        for name,_ in actions:
            if name not in seen:self.results.append({'id':name,'status':'NOT_RUN','detail':'filtered, --long not enabled, or stopped after failure','elapsed_ms':0})
        kernel_errors=[]
        for kind,protocol in [(socket.SOCK_RAW,getattr(socket,'CAN_RAW',1)),(socket.SOCK_DGRAM,getattr(socket,'CAN_ISOTP',6))]:
            try:
                probe=socket.socket(socket.AF_CAN,kind,protocol);probe.close()
            except OSError as error:kernel_errors.append(f'protocol{protocol}:errno{error.errno}:{error.strerror}')
        self.results.append({'id':'KERNEL-CAN','status':'BLOCKED' if kernel_errors else 'NOT_RUN',
                             'detail':'; '.join(kernel_errors) if kernel_errors else 'AF_CAN available; dedicated on-host kernel integration has not run in this suite',
                             'elapsed_ms':0})
        self.write_report();return not any(item['status']=='FAIL' for item in self.results)

    def cleanup(self):
        for client in self.raw_clients:
            try:client.close()
            except OSError:pass
        super().cleanup()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir',type=Path,default=Path('build/v1'))
    parser.add_argument('--driver',type=Path)
    parser.add_argument('--simulator',type=Path,default=Path('sourceCode/simulators/ecu_simulator.py'))
    parser.add_argument('--report',type=Path)
    parser.add_argument('--keep-artifacts',type=Path)
    parser.add_argument('--fail-fast',action='store_true')
    parser.add_argument('--only',action='append',default=[])
    parser.add_argument('--long',action='store_true',help='Run actual120s/300s expiry and1024Begin capacity (~7min)')
    parser.add_argument('--fixture-ecu',choices=['count','bytes','descriptors','late','fc_silence'])
    parser.add_argument('--fixture-port',type=int,default=0)
    parser.add_argument('--fixture-trace',type=Path)
    args=parser.parse_args()
    if args.fixture_ecu:return FixtureSimulator.run(args)
    if args.keep_artifacts:
        root=args.keep_artifacts.resolve();root.mkdir(parents=True,exist_ok=False);temporary=None
    else:
        temporary=tempfile.TemporaryDirectory(prefix='tcu-v2-');root=Path(temporary.name)
    suite=V2Suite(args,root)
    try:
        success=suite.execute()
    except Exception as error:
        suite.results.append({'id':'HARNESS','status':'FAIL','detail':f'{type(error).__name__}: {error}'})
        print(f'FAIL HARNESS: {error}',flush=True);suite.write_report();success=False
    finally:
        suite.cleanup()
        if temporary:temporary.cleanup()
    return 0 if success else 1


if __name__=='__main__':sys.exit(main())
