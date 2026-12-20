#!/usr/bin/env python3
"""Mechanical guards; main-agent architecture review remains mandatory."""
from pathlib import Path
import re
import sys

ROOT=Path(__file__).resolve().parents[1]
errors=[]
owned=[*Path(ROOT/'sourceCode/services').rglob('*'),*Path(ROOT/'sourceCode/tools').rglob('*')]
for path in owned:
    if not path.is_file() or path.suffix not in ('.h','.hpp','.cpp','.cc'):
        continue
    relative=path.relative_to(ROOT)
    text=path.read_text()
    if re.search(r'(?i)(?:^|[/_])v\d+(?:[/_.]|$)|V\d+',str(relative)):
        errors.append(f'{relative}: increment version in live source path')
    for pattern,reason in [
        (r'nlohmann|#\s*include\s*[<"](?:v1/Rpc|.*json)', 'JSON dependency/generic RPC include'),
        (r'IJsonService|\bRuntime::Call\b|\btcu::v[12]\b', 'superseded generic runtime'),
        (r'\bsqlite3?\b', 'unapproved SQLite implementation dependency'),
        (r'BinderAuth|\bHMAC\b|TCU_AUTH_CONFIG|TCU_ID|IAuthorizationPolicy', 'removed internal credential/auth implementation')]:
        if re.search(pattern,text):errors.append(f'{relative}: {reason}')
if (ROOT/'sourceCode/support').exists():
    errors.append('sourceCode/support: use native Binder APIs directly')
if (ROOT/'sourceCode/common').exists():
    errors.append('sourceCode/common: superseded RPC tree must be removed')
if (ROOT/'sourceCode/third_party/nlohmann').exists():
    errors.append('vendored nlohmann must be removed')
for service,header in [('mcu','IMCUMgr'),('diagnostic','IDiagnosticMgr'),('remotediag','IRemoteDiagMgr'),('ada','IADAMgr'),('power','IPowerMgr'),('connectivity','IConnectivityMgr'),('vehicle-data','IVehicleDataMgr')]:
    folder=ROOT/'sourceCode/services'/service/'interface'
    binding = 'ADAApi' if service == 'ada' else header
    if not all((folder/name).is_file() for name in (header+'.h', binding+'.h', binding+'.cpp')):
        errors.append(f'{service}: concrete interface declaration/binding .cpp missing')
        continue
    text='\n'.join(p.read_text() for p in folder.glob('*.h'))
    for required in ['ipc::rpc::ServiceProxy<','ipc::rpc::ServiceStub<','using Proxy =','using Stub =']:
        if required not in text:errors.append(f'{service}: missing native binding element {required}')
if errors:
    print('\n'.join(errors));sys.exit(1)
print('PASS architecture guards: one current typed native binding per deployed service; no JSON runtime/dependency')
