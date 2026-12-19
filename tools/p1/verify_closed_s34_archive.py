#!/usr/bin/env python3
"""Verify/extract a root-exported S34 archive locally; never contacts equipment.

Pass the size/hash observed by the physical owner. Original files are read-only;
the destination must be new. Failed attempts remain available for inspection.
"""
import argparse, datetime, gzip, hashlib, json, os, re, tarfile
from pathlib import Path, PurePosixPath

MIB=1024*1024
META={'export-final-01/'+n for n in ('files.txt','source.sha256','source.sizes','source.identity','source.allocation')}
BOOT='6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
START='2026-12-18T23:36:13Z'
LAUNCHER_SHA='9f10bcbfba2a20988021ea5c466e804a3a2b7f707ccb27c360879b0f275a405a'
MANIFEST_SHA='9bd016b62b760df8e7e7a035e48e91888d6c933617f0c26070929844c80d1437'
INPUTS={
 '/run/p0/p1-stock-amd64v1-s34-01/runtime/bin/linux_direct16':'4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d',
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
        re.fullmatch(r'sample-34/[A-Za-z0-9_./-]+',name),'unexpected member path')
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

def validate_s34(out,receipt,raw,end):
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
    sample=lambda name:read('sample-34/'+name).strip()
    need(sample('raw-status')==str(raw) and sample('end.utc')==end and sample('start.utc')==START and sample('host-boot-id')==BOOT,'S34 outcome identity')
    need(sample('runner-pid')=='31202','runner PID')
    stat=sample('runner-start.stat');need(stat.split(' ',1)[0]=='31202' and stat.rsplit(') ',1)[1].split()[19]=='8978916','runner starttime')
    completion=json.loads(sample('completion.json'))
    need(completion.get('schema')=='p1-s34-completion-v1' and completion.get('runner_raw_status')==raw and
         completion.get('kde_claimed') is False and completion.get('guest_acceptance_claimed') is False,'completion record')
    need(files['sample-34/runtime-manifest.json']['sha256']==MANIFEST_SHA,'native06 manifest')
    need(files['sample-34/launcher.sh']['sha256']==sample('launcher.sha256')==LAUNCHER_SHA,'launcher seal')
    need(hashes(sample('final-inputs.sha256'))==INPUTS,'five original input seals')
    need('S34_COMPLETE raw_status='+str(raw) in read('sample-34/supervisor.stdout').splitlines(),'supervisor completion')
    return dict(schema='exoboot-s34-archive-verification-v1',verified=True,
        source_outcome={'raw_status':raw,'end_utc':end,'runner_pid':31202,'runner_starttime':8978916},
        extracted_directory=str(out),cow_bytes=sizes['cow/tmpfs/root.cow'],
        cow_sha256=expected['cow/tmpfs/root.cow'],source_identity_inventory_verified=True,
        source_allocation_inventory_verified=True,guest_acceptance_claimed=False,kde_claimed=False,**receipt)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive',type=Path,required=True);parser.add_argument('--bytes',type=int,required=True)
    parser.add_argument('--sha256',required=True);parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--raw-status',type=int,required=True)
    parser.add_argument('--end-utc',required=True)
    args=parser.parse_args();os.umask(0o077)
    need(0<=args.raw_status<=255,'shell raw status')
    need(re.fullmatch(r'20[0-9]{2}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z',args.end_utc),'end UTC format')
    need(datetime.datetime.fromisoformat(args.end_utc.replace('Z','+00:00'))>=
         datetime.datetime.fromisoformat(START.replace('Z','+00:00')),'end precedes start')
    result=validate_s34(args.output,extract_verified(args.archive,args.bytes,args.sha256,args.output),args.raw_status,args.end_utc)
    with (args.output/'verification.json').open('x') as stream:
        json.dump(result,stream,indent=2);stream.write('\n');stream.flush();os.fsync(stream.fileno())
    print(json.dumps({k:v for k,v in result.items() if k!='files'},indent=2))

if __name__=='__main__':main()
