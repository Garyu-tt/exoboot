#!/usr/bin/env python3
"""Read immutable guest scripts as data and locate the limits of G09/G10 evidence."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import shlex
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
SOURCES = '473796fd5caec9b57ad96207cd8af534c909e3a6fe8765e3b76d063808a097ea'
IMAGE = '4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3'
SCRIPT = 'a629e30b43e5956a70063c0ea9f8b7c9ae8ddbf281f1ec9aad47b6703f2c7916'
G04 = 'p1-g04-native12-physical-20261220'
RUN = {'g09':'p1-g09-native17-physical-20261220', 'g10':'p1-g10-native18-physical-20261221'}


def need(ok, what):
    if not ok:
        raise ValueError(what)


def digest(data):
    return hashlib.sha256(data.encode('ascii') if type(data) is str else data).hexdigest()


def read(path, pin, maximum=131072):
    need(path.is_file() and not path.is_symlink() and 0 < path.stat().st_size <= maximum, 'file')
    data = path.read_bytes()
    need(digest(data)==pin, 'file digest')
    return data


def inputs(root, image):
    files = {}
    for entry in read(HERE/'sources.sha256', SOURCES).decode().splitlines():
        seal,path = entry.split('  ')
        files[path] = read(root/path,seal)
    return files,read(image,IMAGE,9015808)


def selected(source, keys, **context):
    """Select named pure definitions only from SHA-pinned public Python sources."""
    want = keys.split()
    nodes = []
    for node in ast.parse(source).body:
        if isinstance(node,ast.FunctionDef):
            name = node.name
        elif isinstance(node,ast.Assign) and len(node.targets)==1 and isinstance(node.targets[0],ast.Name):
            name = node.targets[0].id
        else:
            continue
        if name in want:
            nodes.append(node)
    need(len(nodes)==len(want),'helper selection')
    exec(compile(ast.Module(body=nodes,type_ignores=[]),'sealed-helper','exec'),context)
    return {k:context[k] for k in want}


def check_flow(text):
    """Line numbers refer to the unchanged 250-line xorg.sh in the G02 trailer."""
    rows = text.splitlines()
    need(len(rows)==250 and rows[187]=='clients)' and rows[225]=='_message)', 'case boundaries')
    for line,part in (
        (214,'guest bounded /usr/bin/xdpyinfo '),(215,'status=$?'),(216,'> "$C/xdpyinfo.status"'),
        (217,'[ "$status" = 0 ] &&'),(219,'|| fail authenticated_screen'),
        (222,'_message "$nonce" "$self_sha" </dev/null > "$C/supervisor.stdout" 2> "$C/supervisor.stderr" &'),
        (223,'"$!" > "$C/supervisor.dispatch.pid"'),(224,'G02_XORG_CLIENT_DISPATCHED '),
        (240,'guest exec /usr/bin/xmessage '),(242,'> "$C/xmessage.stdout" 2> "$C/xmessage.stderr" &'),
        (243,'cpid=$!'),(244,'> "$C/xmessage.pid"'),(246,'wait "$cpid"; status=$?'),
        (247,'"$status" > "$C/xmessage.exit"'),(248,'G02_XMESSAGE_EXIT nonce=%s status=%s ')):
        need(part in rows[line-1], 'output path or control flow')
    need(rows[247].endswith('"$nonce" "$status" "$C"') and text.count('G02_XMESSAGE_EXIT')==1,
         'supervisor output')


def derive(files,image,run):
    common = selected(files[G04+'/make_g04.py'],
                      'digest require original_files seals fast CPIO TAIL MANIFEST O D BUS DRIVERS '
                      'GUARD TOPOLOGY CARD HEADER PRIVATE',hashlib=hashlib)
    original = common['original_files'](image)
    base = original[common['O']+'/xorg.sh']
    need(digest(base)==SCRIPT and len(base)==15219,'G02 diagnostic')
    check_flow(base)
    raw = {p.split('/')[1]:v for p,v in files.items() if p.startswith(RUN[run]+'/')}
    gen = selected(raw['make_'+run+'.py'],'N T SUCCESS revised payloads status_command',
                   shlex=shlex,**common)
    read_script, script, manifest = gen['revised'](original)
    payload = gen['payloads'](original,read_script,script,manifest)
    seals = json.loads(raw['payloads.json'])
    for name,value in [('xorg.sh',script),('SHA256SUMS',manifest),('readiness.sh',read_script),
                       *((k+'.txt',v) for k,v in payload.items())]:
        need(seals[name]==dict(bytes=len(value),sha256=digest(value)), 'derived file')
    tail = base[base.index('\nclients)\n')+1:]
    need(script.endswith(tail) and script.count('G02_XMESSAGE_EXIT')==1, 'changed client handling')
    need(set(payload)=={'readiness','xsetup','xorg-start','status','clients'}
         and all(part not in cmd for part in ('supervisor.stdout','xmessage.exit','xmessage.stdout',
                                               'G02_XMESSAGE_EXIT') for cmd in payload.values()),
         'unexpected guest output transport')
    b = SimpleNamespace(**selected(raw[run+'_binding.py'],
                        'NONCE PREVIOUS_NONCE SOURCE_NONCE STALE_NONCES PAYLOADS'))
    need(b.NONCE==gen['N'] and digest(payload['clients'])==b.PAYLOADS['clients'], 'client seal')
    c = selected(raw['collect_'+run+'_capture.py'],'HEADER PIXELS STATIC_CAPTURE LOGS')
    logs = selected(raw['verify_'+run+'_prefix.py'],'LIMITS')['LIMITS']
    need(set(logs)=={'runner.log','serial.log','memory-samples.tsv'}
         and set(c['STATIC_CAPTURE'])=={'frame.json','frame.ppm','capture-request.txt',
                                       'capture-status.txt','preclient-producer.txt'}
         and set(c['LOGS'])=={'runner.log','serial.log'}, 'changed capture inventory')
    guard, = [line for line in raw[run+'_phase.awk'].splitlines() if b'G02_XMESSAGE_EXIT' in line]
    need(b'bad = 1' in guard, 'changed phase guard')
    result = dict(xorg_script_sha256=digest(script), unchanged_client_cases_sha256=digest(tail),
                  clients_bytes=len(payload['clients']),clients_sha256=b.PAYLOADS['clients'],
                  guest_wait_status_exported=False, guest_application_stdout_exported=False,
                  dispatch_implies_xmessage_exit=False, xmessage_exit_status=None)
    return result,raw,b,payload['clients'].encode()


def audit(root,image):
    files,cpio = inputs(root,image)
    out = {k:derive(files,cpio,k)[0] for k in RUN}
    need(out['g09']['unchanged_client_cases_sha256']==out['g10']['unchanged_client_cases_sha256']
         and out['g09']['clients_sha256']!=out['g10']['clients_sha256'], 'series separation')
    prior = json.loads(files[RUN['g09']+'/g09-closure.json'])
    published = files[RUN['g09']+'/G09-CLIENT-2314.md'].decode()
    serial = prior['terminal_files']['serial.log']
    need(prior['terminal_checkpoint'] is True and prior['serial']['client_dispatch_verified'] is True
         and prior['serial']['authenticated_xdpyinfo_status']==0
         and prior['serial']['xmessage_execution_verified'] is False
         and serial['size']==90949 and '90,949-byte serial prefixes' in published
         and serial['sha256'] in published, 'public boundary')
    return dict(schema='g02-client-output-audit-v1', inputs_sha256=SOURCES, cpio_sha256=IMAGE,
                original_xorg_sha256=SCRIPT, sources=out,
                g09_public_evidence=dict(authenticated_xdpyinfo_status=0, client_dispatch_verified=True,
                    final_serial_matches_client_prefix=True,terminal_serial=serial,xmessage_execution_verified=False),
                physical_g10_result_evaluated=False)


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    parser.add_argument('--evidence',type=Path,required=True)
    parser.add_argument('--cpio',type=Path,required=True)
    args = parser.parse_args()
    print(json.dumps(audit(args.evidence,args.cpio),sort_keys=True,indent=2))
