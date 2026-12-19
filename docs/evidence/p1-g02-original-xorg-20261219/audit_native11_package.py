#!/usr/bin/env python3
"""Independent native11 package/qualification audit. Read only; no device access."""
from pathlib import Path, PurePosixPath
import datetime, hashlib, json, os, re, struct, subprocess, tarfile, gzip
ROOT=Path(__file__).resolve().parent
PREV=ROOT.parent/'p1-runtime-probe-2645-10'
OUT=ROOT/'build-01'
EXPECTED_COMMIT='eb8e343d44fd297e2dee77eefabb5450288d1913'
EXPECTED_TREE='c55520da489697983255c5db4d6cdce1b2e32bf4'
EXPECTED_BUILDER='0aa0bed1bb8bc1200240575b2f2ad404f95d1a6caa436b27de83e0fedfb6813f'
def digest(b):return hashlib.sha256(b).hexdigest()
def sha(p):return digest(p.read_bytes())
def load(p):return json.loads(p.read_text())
def elf_machine(p):
 b=p.read_bytes()[:64]
 assert b[:6]==b'\x7fELF\x02\x01',str(p)
 return struct.unpack_from('<H',b,18)[0]
def exact_lines(p,expected):
 lines=p.read_text().splitlines()
 for line in expected:assert lines.count(line)==1,(str(p),line)
 return sha(p)
def safe_name(n):
 p=PurePosixPath(n)
 assert n==p.as_posix() and not p.is_absolute() and '..' not in p.parts and n not in ('','.','..'),n
 return p
def current_source(p):
 def git(*args):return subprocess.check_output(['git','-C',str(p),*args],text=True).strip()
 assert git('rev-parse','HEAD')==EXPECTED_COMMIT
 assert git('rev-parse','HEAD^{tree}')==EXPECTED_TREE
 assert not git('status','--porcelain')
status=load(ROOT/'status.json')
assert status['state']=='complete' and status['rc']==0,'build not accepted'
driver=load(ROOT/'native11-audit.json')
admission=load(ROOT/'source-admission.json')
assert driver['pass'] is True and driver['physical_execution'] is False
assert driver['source_commit']==EXPECTED_COMMIT and driver['tree']==EXPECTED_TREE
assert admission['commit']==EXPECTED_COMMIT and admission['tree']==EXPECTED_TREE
S=Path(admission['source']);current_source(S)
for n,h in admission['files'].items():assert sha(ROOT/n)==h,n
assert admission['files']['build_runtime.py']==EXPECTED_BUILDER
assert sha(ROOT/'source.bundle')==admission['bundle_sha256']
heads=subprocess.check_output(['git','bundle','list-heads',str(ROOT/'source.bundle')],text=True)
assert any(l.split()[0]==EXPECTED_COMMIT for l in heads.splitlines())
commands=load(OUT/'commands.json'); previous=load(PREV/'build-01/commands.json')
assert len(commands)==len(previous)==147 and len(set(c['name'] for c in commands))==147
assert [(c['name'],c['exit_code']) for c in commands]==[(c['name'],c['exit_code']) for c in previous]
assert sum(c['exit_code']!=0 for c in commands)==37
for c in commands:
 for stream in ('stdout','stderr'):
  assert sha(OUT/(c['name']+'.'+stream))==c[stream+'_sha256'],(c['name'],stream)
R=OUT/'runtime'; M=load(R/'MANIFEST.json'); old=load(PREV/'build-01/runtime/MANIFEST.json')
assert M['skrillex_commit']==EXPECTED_COMMIT and M['skrillex_tree']==EXPECTED_TREE
assert M['commands']==commands and M['physical_execution'] is False and M['guest_modified'] is False
assert M['original_kernel_unchanged'] is True and M['donor_unchanged'] is True
assert M['cpu_profile_flags']==old['cpu_profile_flags'] and M['cpu_profile']=='experimental-amd64-v1'
assert M['native_source_archive_sha256']==admission['files']['native-source.tgz']
assert M['source_bundle_sha256']==admission['bundle_sha256']
assert M['exoboot_source']==old['exoboot_source']
manifest={x['path']:x for x in M['files']};assert len(manifest)==len(M['files'])
expected=set(manifest)|{'MANIFEST.json','SHA256SUMS'}
assert {p.relative_to(R).as_posix() for p in R.rglob('*') if p.is_file() or p.is_symlink()}==expected
oldfiles={x['path']:x for x in old['files']}
unchanged_libraries={}
for n,x in manifest.items():
 safe_name(n)
 p=R/n
 assert p.stat().st_size==x['bytes'] and sha(p)==x['sha256'],n
 if 'symlink_target' in x:
  assert p.is_symlink() and os.readlink(p)==x['symlink_target']
  assert '/' not in x['symlink_target'] and p.resolve().parent==p.parent.resolve()
 else:assert p.is_file() and not p.is_symlink()
 if n.startswith('lib/'):
  assert x==oldfiles[n],n;unchanged_libraries[n]=x['sha256']
assert set(unchanged_libraries)=={n for n in oldfiles if n.startswith('lib/')}
assert sha(R/'bin/linux_direct16')!=oldfiles['bin/linux_direct16']['sha256']
assert elf_machine(R/'bin/linux_direct16')==183
sums={}
for l in (R/'SHA256SUMS').read_text().splitlines():
 h,n=l.split('  ',1);assert re.fullmatch('[a-f0-9]{64}',h) and n not in sums;sums[n]=h
assert set(sums)=={n for n in expected if n!='SHA256SUMS' and not (R/n).is_symlink()}
assert all(sha(R/n)==h for n,h in sums.items())
receipt=load(OUT/'bundle-receipt.json')
archive=OUT/'integrated-runtime-arm64-addon.tar.gz'
assert Path(receipt['archive']).resolve()==archive.resolve()
assert receipt['sha256']==sha(archive) and receipt['bytes']==archive.stat().st_size
assert receipt['binary_sha256']==sha(R/'bin/linux_direct16') and receipt['manifest_sha256']==sha(R/'MANIFEST.json')
# Read gzip to EOF to verify the trailer, then compare every tar member to its on-disk source.
raw=gzip.decompress(archive.read_bytes())
seen=set();regular=0;links=0
with tarfile.open(archive,'r:gz') as t:
 for member in t.getmembers():
  n=member.name;safe_name(n)
  assert n in expected and n not in seen,n;seen.add(n)
  p=R/n
  if member.issym():
   assert p.is_symlink() and member.linkname==os.readlink(p) and member.size==0
   links+=1
  else:
   assert member.isfile() and not p.is_symlink() and member.size==p.stat().st_size
   assert digest(t.extractfile(member).read())==sha(p),n
   regular+=1
assert seen==expected
assert regular+links==len(expected)
controls={}
for mode,arch in [('amd64',62),('aarch64',183)]:
 x=driver['additional_full_profile_movd'][mode];binary=Path(x['binary'])
 assert sha(binary)==x['sha256'] and binary.stat().st_size==x['bytes'] and elf_machine(binary)==arch
 assert all(sha(Path(p))==h for p,h in x['libraries'].items())
 required=['Legacy scalar/packed moves USIR PASS cases=8598']
 if mode=='amd64':required+=['G02 MOVD/MOVQ stores native AMD64 PASS cases=96']
 else:required+=['Legacy scalar/packed moves AArch64 PASS cases=8598']
 output=ROOT/('test-full-movd-'+mode+'.stdout')
 assert output.read_text()==x['stdout']
 stdout_sha=exact_lines(output,required)
 buildlog=ROOT/('build-full-movd-'+mode+'.stdout')
 text=buildlog.read_text()
 for flag in M['cpu_profile_flags']:assert flag in text,(mode,flag)
 for lib in x['libraries']:assert lib in text,(mode,lib)
 controls[mode]={'binary':str(binary),'sha256':x['sha256'],'bytes':x['bytes'],'elf_machine':arch,'stdout_sha256':stdout_sha,'build_stdout_sha256':sha(buildlog),'libraries':x['libraries'],'required_markers':required}
current_source(S)
result={'schema':'native11-independent-package-audit-v1','utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'pass':True,'source_commit':EXPECTED_COMMIT,'source_tree':EXPECTED_TREE,'archive_sha256':receipt['sha256'],'archive_bytes':archive.stat().st_size,'uncompressed_tar_sha256':digest(raw),'uncompressed_tar_bytes':len(raw),'regular_members':regular,'symlink_members':links,'runtime_sha256':receipt['binary_sha256'],'manifest_sha256':receipt['manifest_sha256'],'command_count':len(commands),'verified_streams':2*len(commands),'expected_nonzero':37,'unchanged_library_files':unchanged_libraries,'controls':controls,'physical_execution':False,'guest_modified':False}
with (ROOT/'native11-independent-package-audit.json').open('x') as f:json.dump(result,f,indent=2);f.write('\n')
print(json.dumps(result))
