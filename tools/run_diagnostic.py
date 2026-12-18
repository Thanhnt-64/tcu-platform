#!/usr/bin/env python3
"""Launch current separate-process diagnostic services and the native C++ CLI."""
import argparse
import os
from pathlib import Path
import queue
import secrets
import signal
import subprocess
import sys
import tempfile
import threading
import time
import uuid


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir',type=Path,default=Path('build/diagnostic/bin'))
    parser.add_argument('--target',default='CURRENT_TCU')
    parser.add_argument('--uds',action='append')
    parser.add_argument('--functional',action='store_true')
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[1];base=args.build_dir.resolve()
    programs=['driver','mcu-service','remotediag-service','diagnostic-service','ada-service','diagnostic-cli']
    if any(not (base/name).is_file() for name in programs):parser.error('run make build-diagnostic first')
    output=root/'build/diagnostic/runs';output.mkdir(parents=True,exist_ok=True)
    artifacts=Path(tempfile.mkdtemp(prefix='demo-',dir=output));children=[]
    roles={'tester':'TESTER','ada':'NETWORK_MANAGER','remote':'DIAG_BRIDGE','mcu':'SERVICE','diag':'SERVICE'}
    actors={name:(role,str(uuid.uuid4()),secrets.token_hex(32).upper()) for name,role in roles.items()}
    trust={'tester':['tester'],'ada':['ada','tester'],'remote':['remote','ada'],'mcu':['mcu','ada','remote'],'diag':['diag','remote']}
    def env(actor=None):
        result={**os.environ,'IPC_LOG_DIR':str(artifacts/'logs'),'IPC_LOG_CONSOLE':'0'}
        result.pop('TCU_ID',None);result.pop('TCU_AUTH_CONFIG',None)
        if actor:
            result['TCU_ID']=actor
            result['TCU_AUTH_CONFIG']='\n'.join(' '.join((name,*actors[name])) for name in trust[actor])
        return result
    def start(command,prefix,actor=None,extra=None):
        proc=subprocess.Popen([str(x) for x in command],cwd=artifacts,env={**env(actor),**(extra or {})},text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        lines=queue.Queue()
        def drain():
            for line in proc.stdout:lines.put(line.rstrip())
            lines.put(None)
        reader=threading.Thread(target=drain,daemon=True);reader.start();children.append((proc,reader))
        deadline=time.monotonic()+10
        while time.monotonic()<deadline:
            try:line=lines.get(timeout=max(.01,deadline-time.monotonic()))
            except queue.Empty:break
            if line is None:break
            if line.startswith(prefix):print(line,file=sys.stderr);return line.split()[-1]
        raise RuntimeError(f'{prefix.strip()} readiness failed (exit={proc.poll()})')
    try:
        port=start([base/'driver',0],'READY driver ')
        sim=start([sys.executable,root/'sourceCode/simulators/ecu_simulator.py','--port',0,'--trace',artifacts/'can-frames.jsonl'],'READY ecu-simulator ')
        start([base/'mcu-service',port],'READY tcu.mcu ','mcu',{'TCU_MCU_TRANSPORT':'simcan','TCU_SIMCAN_PORT':sim})
        start([base/'remotediag-service',port],'READY tcu.remotediag ','remote')
        start([base/'diagnostic-service',port],'READY tcu.diagnostic ','diag',{'TCU_DIAG_STATE_DIR':str(artifacts/'diagnostic-state')})
        start([base/'ada-service',port],'READY tcu.ada ','ada')
        code=0
        for uds in args.uds or ['22F190']:
            reply=subprocess.run([str(base/'diagnostic-cli'),port,args.target,uds,'FUNCTIONAL' if args.functional else 'PHYSICAL'],env=env('tester'),cwd=artifacts,text=True,capture_output=True,timeout=20)
            sys.stdout.write(reply.stdout);sys.stderr.write(reply.stderr)
            if reply.returncode not in (0,2):raise RuntimeError(f'CLI failed (exit={reply.returncode})')
            code=max(code,reply.returncode)
        return code
    finally:
        for proc,reader in reversed(children):
            if proc.poll() is None:
                proc.send_signal(signal.SIGTERM)
                try:proc.wait(timeout=6)
                except subprocess.TimeoutExpired:proc.kill();proc.wait(timeout=3)
            reader.join(timeout=1)
            if proc.stdout:proc.stdout.close()
        print(f'Artifacts: {artifacts}',file=sys.stderr)


if __name__=='__main__':
    try:sys.exit(main())
    except (RuntimeError,subprocess.TimeoutExpired) as error:print(str(error),file=sys.stderr);sys.exit(1)
