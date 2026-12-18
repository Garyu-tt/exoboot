#!/usr/bin/env python3
from pathlib import Path
import base64, hashlib, json, time
RUN=Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-rootfs-06-network/reference-f622be1-network-09-strace')
start=json.loads((RUN/'started.json').read_text())
assert start['source_commit']=='f622be1e1c89537b8a08f1fcc94c8267614a3a28'
assert Path('/proc/'+str(start['timeout_pid'])+'/stat').read_text().split()[21]==start['timeout_proc_starttime']
deadline=time.monotonic()+600
offsets={}
with (RUN/'output-observation.jsonl').open('x') as stream:
    def emit(value):
        stream.write(json.dumps(value,separators=(',',':'))+'\n');stream.flush()
    emit({'kind':'observer_start','wall_ns':time.time_ns(),'monotonic_ns':time.monotonic_ns(),'read_only':True,'scope':'Output file visibility, not exact guest instruction timestamps; initial bytes are historical.','finite_seconds':600,'started_json_sha256':hashlib.sha256((RUN/'started.json').read_bytes()).hexdigest()})
    for name in ['serial.log','runner.log']:
        data=(RUN/name).read_bytes();offsets[name]=len(data)
        emit({'kind':'historical_snapshot','wall_ns':time.time_ns(),'monotonic_ns':time.monotonic_ns(),'file':name,'offset':0,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'base64':base64.b64encode(data).decode()})
    while time.monotonic()<deadline:
        for name in offsets:
            with (RUN/name).open('rb') as f:
                f.seek(offsets[name]);data=f.read()
            if data:
                emit({'kind':'observed_append','wall_ns':time.time_ns(),'monotonic_ns':time.monotonic_ns(),'file':name,'offset':offsets[name],'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'base64':base64.b64encode(data).decode()})
                offsets[name]+=len(data)
        if (RUN/'result.json').exists():break
        time.sleep(0.1)
    emit({'kind':'observer_end','wall_ns':time.time_ns(),'monotonic_ns':time.monotonic_ns(),'result_present':(RUN/'result.json').exists(),'offsets':offsets})
