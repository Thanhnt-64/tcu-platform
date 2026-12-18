#!/usr/bin/env python3
"""Check native authenticated V1 RPC with ephemeral actor credentials."""
import argparse,json,os,secrets,signal,subprocess,tempfile,queue,threading
from pathlib import Path

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--build-dir',type=Path,required=True)
    args=parser.parse_args();base=args.build_dir.resolve()
    registry={'probe':{'role':'SERVICE','instance':'probe-1','key':secrets.token_hex(32)},
              'tester':{'role':'TESTER','instance':'tester-1','key':secrets.token_hex(32)}}
    processes=[]
    with tempfile.TemporaryDirectory(prefix='tcu-v1-rpc-') as scratch:
        def env(actor,entries=None):
            return {**os.environ,'TCU_V1_ID':actor,'TCU_V1_AUTH_JSON':json.dumps(entries or registry),
                    'IPC_LOG_DIR':scratch+'/logs','IPC_LOG_CONSOLE':'0'}
        def ready(command,prefix,environment=None):
            proc=subprocess.Popen([str(x) for x in command],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                  text=True,cwd=scratch,env=environment)
            processes.append(proc);lines=queue.Queue()
            def read():
                for line in proc.stdout:lines.put(line.rstrip())
                lines.put(None)
            threading.Thread(target=read,daemon=True).start()
            while True:
                line=lines.get(timeout=8)
                if line is None:raise AssertionError('process exited before readiness')
                if line.startswith(prefix):return line
        try:
            port=ready([base/'binder/driver',0],'READY driver ').split()[-1]
            ready([base/'rpc-probe',port],'READY test.rpc ',env('probe'))
            command=[str(base/'v1-client'),port,'test.rpc','0x1fff']
            result=subprocess.run(command,input='{"probe":true}',text=True,capture_output=True,
                                  env=env('tester',{'tester':registry['tester']}),timeout=8,cwd=scratch)
            assert result.returncode==0,result.stderr
            value=json.loads(result.stdout)
            assert value['role']=='TESTER' and value['instance']=='tester-1' and value['echo']['probe'] is True
            wrong={'tester':{**registry['tester'],'key':secrets.token_hex(32)}}
            rejected=subprocess.run(command,input='{}',text=True,capture_output=True,
                                    env=env('tester',wrong),timeout=8,cwd=scratch)
            assert rejected.returncode!=0,'wrong authentication key accepted'
            print('PASS V1 native RPC authenticated caller/reply, identity binding and wrong-key rejection')
        finally:
            for proc in reversed(processes):
                if proc.poll() is None:
                    proc.send_signal(signal.SIGTERM)
                    try:proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:proc.kill();proc.wait(timeout=5)
                if proc.stdout:proc.stdout.close()

if __name__=='__main__':main()
