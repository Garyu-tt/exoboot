#!/usr/bin/env python3
"""Verify/extract a root-exported S35 archive locally; never contacts equipment.

Pass the size/hash observed by the physical owner. Original files are read-only;
the destination must be new. Failed attempts remain available for inspection.
"""
import argparse, datetime, gzip, hashlib, json, os, re, tarfile
from pathlib import Path, PurePosixPath

MIB=1024*1024
META={'export-final-01/'+n for n in ('files.txt','source.sha256','source.sizes','source.identity','source.allocation')}
BOOT='6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
START='2026-12-19T13:42:15Z'
PID=24167
STARTTIME=14055166
SOURCE='df4adc4b074d9fbe96ec29cff298e11bec175c58'
SOURCE_TREE='c96942e46fef49eeeed87a64275fe843457df393'
PACKAGE_SHA='278c65edcb655ac17908334469bb48de0625dbfa62116edc37cc10dce8516093'
COW_MOUNT='/run/p0/p1-stock-amd64v1-s35-01/cow/tmpfs'
LAUNCHER_SHA='811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583'
MANIFEST_SHA='a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900'
INPUTS={
 '/run/p0/p1-stock-amd64v1-s35-01/runtime/bin/linux_direct16':'fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b',
 '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1':'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b',
 '/run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic':'fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be',
 '/run/p0/p1-stock-amd64v1-s32-01/initrd.img':'fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874',
 '/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz':'91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f'}

def need(condition,message):
    if not condition:raise ValueError(message)
def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as stream:
        for data in iter(lambda:stream.read(65536),b''):h.update(data)
    return h.hexdigest()
def identity(path):
    s=path.stat();return [s.st_dev,s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns]
def safe_name(name):
    p=PurePosixPath(name)
    need(not p.is_absolute() and str(p)==name and '..' not in p.parts,'noncanonical member')
    need(name in META or name=='cow/tmpfs/root.cow' or
        re.fullmatch(r'sample-35/[A-Za-z0-9_./-]+',name),'unexpected member path')
    return name
def hashes(text):
    result={}
    for line in text.splitlines():
        match=re.fullmatch(r'([0-9a-f]{64})  (.+)',line)
        need(match is not None,'malformed SHA256SUMS')
        value,name=match.groups();need(name not in result,'duplicate hash entry');result[name]=value
    return result

def extract_verified(archive,expected_bytes,expected_sha,out):
    need(not archive.is_symlink() and archive.resolve()==archive.absolute(),'archive link')
    before=identity(archive)
    need(0<expected_bytes<=176*MIB and before[2]==expected_bytes,'archive size mismatch')
    need(re.fullmatch(r'[0-9a-f]{64}',expected_sha) and digest(archive)==expected_sha,'archive hash mismatch')
    with archive.open('rb') as stream:os.fsync(stream.fileno())
    tar_hash=hashlib.sha256();tar_bytes=0
    with gzip.open(archive,'rb') as stream:
        for data in iter(lambda:stream.read(65536),b''):
            tar_bytes+=len(data);need(tar_bytes<=162*MIB,'inflation bound');tar_hash.update(data)
    with tarfile.open(archive,'r:gz') as source:
        members=[];names=set();total=0
        for member in source:
            name=safe_name(member.name)
            need(member.type in (tarfile.REGTYPE,tarfile.AREGTYPE) and not member.sparse and not member.pax_headers,'nonordinary member')
            need(name not in names and member.size>=0,'duplicate/negative member')
            names.add(name);members.append(member);total+=member.size
            need(len(members)<=261 and total<=161*MIB,'member bound')
        need(out.parent.resolve()==out.parent.absolute(),'destination parent link')
        out.mkdir(mode=0o700,exist_ok=False)
        files={}
        for member in members:
            target=out/member.name;target.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
            h=hashlib.sha256();size=0
            with source.extractfile(member) as src,target.open('xb') as dst:
                for data in iter(lambda:src.read(65536),b''):dst.write(data);h.update(data);size+=len(data)
                dst.flush();os.fsync(dst.fileno())
            need(size==member.size and digest(target)==h.hexdigest(),'member readback mismatch')
            files[member.name]={'bytes':size,'sha256':h.hexdigest()}
    need(identity(archive)==before and digest(archive)==expected_sha,'archive changed')
    return {'archive':str(archive),'archive_bytes':expected_bytes,'archive_sha256':expected_sha,
        'archive_identity':before,'archive_unchanged':True,'archive_file_fsync':True,'gzip_crc_verified':True,
        'uncompressed_tar_bytes':tar_bytes,'uncompressed_tar_sha256':tar_hash.hexdigest(),
        'regular_member_count':len(files),'member_total_bytes':total,'files':files,
        'all_files_fsync_and_readback_verified':True,'directory_power_loss_durability_claimed':False}

def outcome(raw,end):
    need(type(raw) is int and 0<=raw<=255,'shell raw status')
    need(isinstance(end,str) and re.fullmatch(r'20[0-9]{2}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z',end),'end UTC format')
    need(datetime.datetime.fromisoformat(end.replace('Z','+00:00'))>=
         datetime.datetime.fromisoformat(START.replace('Z','+00:00')),'end precedes start')
def process_stat(text,pid):
    prefix,separator,suffix=text.rstrip('\n').rpartition(') ')
    fields=suffix.split()
    need(separator and prefix.startswith(str(pid)+' (') and len(fields)>=20,'process stat PID/shape')
    need(re.fullmatch(r'[0-9]+',fields[19]) and int(fields[19])>0,'process start ticks')
    return fields

def validate_s35(out,receipt,raw,end):
    outcome(raw,end)
    files=receipt['files'];need(META<=files.keys(),'missing source receipts')
    read=lambda name:(out/name).read_text(encoding='ascii')
    source_names=read('export-final-01/files.txt').splitlines()
    need(40<=len(source_names)<=256 and len(set(source_names))==len(source_names),'source inventory count')
    for name in source_names:safe_name(name)
    need(set(source_names)==files.keys()-META,'source inventory mismatch')
    expected=hashes(read('export-final-01/source.sha256'))
    need(set(expected)==set(source_names),'source hash inventory')
    sizes={}
    for line in read('export-final-01/source.sizes').splitlines():
        match=re.fullmatch(r'(\S+) ([0-9]+)',line);need(match is not None,'source size line')
        name,size=match.groups();need(name not in sizes,'duplicate size');sizes[name]=int(size)
    need(set(sizes)==set(source_names),'source size inventory')
    identities={}
    for line in read('export-final-01/source.identity').splitlines():
        match=re.fullmatch(r'(\S+) ([0-9]+):([0-9]+):([0-9]+):([0-9]+):([0-9]+):([0-9]+)',line)
        need(match is not None,'source identity line')
        name,device,inode,size,mtime,ctime,links=match.groups()
        need(name not in identities,'duplicate identity')
        need(name in sizes and int(size)==sizes[name] and int(links)==1,'source identity mismatch')
        identities[name]=[int(value) for value in (device,inode,size,mtime,ctime,links)]
    need(set(identities)==set(source_names),'source identity inventory')
    allocations={}
    for line in read('export-final-01/source.allocation').splitlines():
        match=re.fullmatch(r'(\S+) ([0-9]+)',line)
        need(match is not None,'source allocation line')
        name,blocks=match.groups();need(name not in allocations,'duplicate allocation')
        allocations[name]=int(blocks)
    need(set(allocations)==set(source_names),'source allocation inventory')
    for name in source_names:
        need(files[name]=={'bytes':sizes[name],'sha256':expected[name]},'source seal mismatch: '+name)
    need(0<sizes['cow/tmpfs/root.cow']<=128*MIB,'COW bound')
    need(sum(sizes.values())<=160*MIB,'source byte bound')
    need(source_names==sorted(name for name in source_names if name!='cow/tmpfs/root.cow')+['cow/tmpfs/root.cow'],'exporter inventory order')
    sample=lambda name:read('sample-35/'+name)
    for name,value in [('raw-status',str(raw)),('end.utc',end),('start.utc',START),('host-boot-id',BOOT)]:
        need(sample(name)==value+'\n','S35 outcome identity: '+name)
    owners={}
    for name in ('runner-pid','supervisor-pid','memory-observer.pid','launcher-pid'):
        text=sample(name);need(re.fullmatch(r'[1-9][0-9]{0,9}\n',text),'owner PID record: '+name)
        owners[name]=int(text);need(1<owners[name]<=2147483647,'owner PID bound: '+name)
    need(owners['runner-pid']==PID,'runner PID')
    runner=process_stat(sample('runner-start.stat'),PID)
    need(int(runner[19])==STARTTIME,'runner starttime')
    supervisor=process_stat(sample('supervisor.stat'),owners['supervisor-pid'])
    supervisor_tail=sample('supervisor.stat-tail').split()
    need(len(supervisor_tail)>=20 and supervisor_tail[19]==supervisor[19], 'supervisor starttime record')
    for fields in (supervisor,supervisor_tail):
        need(fields[3]==str(owners['supervisor-pid']) and fields[4]=='0','detached supervisor record')
    expected_completion={'schema':'p1-s35-completion-v1','runner_raw_status':raw,
        'guest_acceptance_claimed':False,'kde_claimed':False,
        'frame_evidence':'raw native-presenter producer/consumer lines in runner.log'}
    need(sample('completion.json')==json.dumps(expected_completion,separators=(',',':'))+'\n','exact completion record')
    need(files['sample-35/runtime-manifest.json']['sha256']==MANIFEST_SHA,'native09 manifest')
    manifest=json.loads(sample('runtime-manifest.json'))
    need(manifest.get('skrillex_commit')==SOURCE and manifest.get('skrillex_tree')==SOURCE_TREE,'native09 source/tree')
    need(files['sample-35/launcher.sh']['sha256']==LAUNCHER_SHA and sample('launcher.sha256')==LAUNCHER_SHA+'\n','launcher seal')
    need(sample('build-contract')==f'source={SOURCE}\ntree={SOURCE_TREE}\npackage_sha256={PACKAGE_SHA}\n','native09 build contract')
    need(sample('final-inputs.sha256')==''.join(f'{value}  {name}\n' for name,value in INPUTS.items()),'five original input seals')
    need('S35_COMPLETE raw_status='+str(raw) in sample('supervisor.stdout').splitlines(),'supervisor completion')
    mount_identity=re.fullmatch(r'([0-9]+):([0-9]+)\n',sample('cow-mount.inode'))
    need(mount_identity is not None,'COW mount identity record')
    cow_device,cow_inode=map(int,mount_identity.groups())
    need(cow_device>0 and cow_inode>0 and identities['cow/tmpfs/root.cow'][0]==cow_device,'COW device consistency')
    need(allocations['cow/tmpfs/root.cow']*512<=128*MIB,'COW allocation bound')
    for name in ('cow-mounted.mounts','start.mounts','end.mounts'):
        rows=[line.split() for line in sample(name).splitlines() if len(line.split())>1 and line.split()[1]==COW_MOUNT]
        need(len(rows)==1 and len(rows[0])==6 and rows[0][2]=='tmpfs','COW mount record: '+name)
        flags=set(rows[0][3].split(','))
        need({'rw','nosuid','nodev','noexec'}<=flags and 'ro' not in flags,'COW mount options: '+name)
    return dict(schema='exoboot-s35-archive-verification-v1',verified=True,
        source_outcome={'raw_status':raw,'end_utc':end,'runner_pid':PID,'runner_starttime':STARTTIME,
                        'start_utc':START,'host_boot_id':BOOT},
        source_contract={'skrillex_commit':SOURCE,'skrillex_tree':SOURCE_TREE,'package_sha256':PACKAGE_SHA,
                         'runtime_manifest_sha256':MANIFEST_SHA,'launcher_sha256':LAUNCHER_SHA},
        owner_records=owners,supervisor_starttime=int(supervisor[19]),owner_records_consistent=True,
        live_owner_absence_independently_verified=False,
        owner_absence_scope='The exporter requires all four owners absent on target; this local verifier checks archived records only.',
        extracted_directory=str(out),cow_bytes=sizes['cow/tmpfs/root.cow'],
        cow_sha256=expected['cow/tmpfs/root.cow'],cow_mount_record_device=cow_device,cow_mount_record_inode=cow_inode,
        cow_mount_record_consistency_verified=True,source_identity_inventory_verified=True,
        source_allocation_inventory_verified=True,guest_acceptance_claimed=False,kde_claimed=False,**receipt)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive',type=Path,required=True);parser.add_argument('--bytes',type=int,required=True)
    parser.add_argument('--sha256',required=True);parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--raw-status',type=int,required=True)
    parser.add_argument('--end-utc',required=True)
    args=parser.parse_args();os.umask(0o077)
    outcome(args.raw_status,args.end_utc)
    result=validate_s35(args.output,extract_verified(args.archive,args.bytes,args.sha256,args.output),args.raw_status,args.end_utc)
    with (args.output/'verification.json').open('x') as stream:
        json.dump(result,stream,indent=2);stream.write('\n');stream.flush();os.fsync(stream.fileno())
    print(json.dumps({k:v for k,v in result.items() if k!='files'},indent=2))

if __name__=='__main__':main()
