#!/usr/bin/env python3
"""Complete unchanged d664 package after correcting a diagnostic-only fixture."""
from pathlib import Path
import base64,gzip,hashlib,io,json,os,shutil,struct,subprocess,sys,tarfile
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
P=B/'p1-integrated-runtime-20261218-v1'
S=P/'source'; PRE=P/'build-v3'; O=P/'build-v4'; O.mkdir(exist_ok=False)
E=B/'p1-host-egl-probe-20261218-v1/build-v2'
V=B/'p1-host-virgl-probe-20261218-v1/build-v1'
D=B/'p1-integrated-deps-20261218-v2'
A=B/'p1-integrated-atomic-20261218-v1'
Z=B/'p1-host-zstd-20261218-v1/build-v2'
COMMIT='d664a40d456fafca979ea6f6ea6b8cac2b570455'
TREE='bd9747e03e92d9575ef713c29204a0d85b8939ad'
CC=Path('/usr/bin/aarch64-linux-gnu-gcc')
def sha(b):return hashlib.sha256(b).hexdigest()
def git(*args):return subprocess.check_output(['git','-C',str(S),*args],text=True).strip()
def save(name,value):(O/name).write_text(json.dumps(value,indent=2)+'\n')
assert git('rev-parse','HEAD')==COMMIT and git('rev-parse','HEAD^{tree}')==TREE
assert not git('status','--porcelain')
assert sha(CC.read_bytes())=='50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603'
prior=json.loads((PRE/'commands.json').read_text())
for item in prior:
 for suffix in ['stdout','stderr']:assert sha((PRE/(item['name']+'.'+suffix)).read_bytes())==item[suffix+'_sha256']
expected={'runtime-cli-help':2,'native-default-serial':3,'native-extended-budget':3,
 'native-refuse-implicit-budget':2,'native-refuse-unbound-output':2,
 'native-invalid-output-cleanup':2,'native-zstd-elf-normal':3,'native-zstd-elf-profile16':3}
for item in prior:
 if item['name']=='native-refuse-missing-nokaslr':
  assert item['exit_code']==3
  continue
 assert item['exit_code']==expected.get(item['name'],0)
assert any(i['name']=='build-integrated-runtime' for i in prior)
save('prior-build-qualification.json',{'source_commit':COMMIT,'source_tree':TREE,'previous':str(PRE),
 'commands':prior,'fixture_error':{'name':'native-refuse-missing-nokaslr',
 'reason':'Omitted --cmdline uses the original default, which contains nokaslr; status3 was valid. The corrected negative supplies explicit --cmdline=console=ttyS0.',
 'source_or_binary_modified':False}})
runtime=O/'runtime';shutil.copytree(PRE/'runtime',runtime,symlinks=True)
binary=runtime/'bin/linux_direct16'
assert sha(binary.read_bytes())==sha((S/'build/aarch64/linux_direct16').read_bytes())
commands=[]
def run(name,args,expected=0,timeout=60):
 argv=[str(x) for x in args]
 r=subprocess.run(argv,cwd=S,capture_output=True,timeout=timeout)
 for suffix,data in [('stdout',r.stdout),('stderr',r.stderr)]:(O/(name+'.'+suffix)).write_bytes(data)
 commands.append({'name':name,'argv':argv,'cwd':str(S),'exit_code':r.returncode,
 'stdout_sha256':sha(r.stdout),'stderr_sha256':sha(r.stderr)})
 save('commands.json',commands);print(json.dumps({'name':name,'exit_code':r.returncode}),flush=True)
 if r.returncode!=expected:raise RuntimeError(name+': '+str(r.returncode)+' '+r.stderr[-2000:].decode(errors='replace'))
 return r
qemu=['qemu-aarch64','-cpu','cortex-a57',E/'runtime/lib/ld-linux-aarch64.so.1','--inhibit-cache',
 '--library-path',str(runtime/'lib')+':'+str(V/'runtime/lib')+':'+str(E/'runtime/lib')]
sys.path.insert(0,str(S/'tests'))
import linux_replay_cli as ordinary
import linux_kernel_zstd_cli as fixtures
kernel=O/'synthetic-bzImage';initrd=O/'synthetic-initrd';initrd.write_bytes(b'I')
elf=fixtures.elf_fixture();frame=fixtures.compressor()(elf)
kernel.write_bytes(fixtures.bz_fixture(frame+struct.pack('<I',len(elf))))
run('native-refuse-explicit-missing-nokaslr',qemu+[binary,kernel,initrd,'64','200','native',
 '--native-kernel-zstd','--cmdline=console=ttyS0'],2)
kernel.write_bytes(fixtures.bz_fixture(frame[:-1]+struct.pack('<I',len(elf))))
run('native-refuse-truncated-zstd',qemu+[binary,kernel,initrd,'64','200','native',
 '--native-kernel-zstd','--cmdline=nokaslr'],2)
stock=B/'p1-stock-gpu-prepared-20261218-v1'
kernels=[p for p in stock.rglob('vmlinuz-6.8.0-151-generic') if p.is_file() and sha(p.read_bytes())=='fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be']
assert kernels
r=run('native-original-kernel-entry',qemu+[binary,kernels[0],initrd,'1536','1000','native',
 '--native-kernel-zstd','--cmdline=console=ttyS0 nokaslr','--profile16','--max-calls=1'],3)
assert b'native-kernel-zstd library=1.5.7' in r.stderr
assert b'bzimage-sha256=fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be' in r.stderr
launcher='''#!/bin/sh
set -eu
test "$#" -ge 2
runtime_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
egl_dir=$1
virgl_dir=$2
shift 2
case "$egl_dir:$virgl_dir" in /*:/*) ;; *) exit 2;; esac
unset LD_PRELOAD LD_AUDIT
export __EGL_VENDOR_LIBRARY_FILENAMES="$egl_dir/nvidia.json"
exec "$egl_dir/lib/ld-linux-aarch64.so.1" --inhibit-cache --library-path "$runtime_dir/lib:$virgl_dir/lib:$egl_dir/lib" "$runtime_dir/bin/linux_direct16" "$@"
'''
(runtime/'run-linux-direct16.sh').write_text(launcher);(runtime/'run-linux-direct16.sh').chmod(0o755)
(runtime/'preflight-bzImage').write_bytes(ordinary.image());(runtime/'preflight-initrd').write_bytes(b'I')
(runtime/'source.bundle').write_bytes((P/'source.bundle').read_bytes())
(runtime/'native-source.tgz').write_bytes(base64.b64decode((P/'native-source.b64').read_bytes()))
recipe=gzip.decompress(base64.b64decode((P/'builder-final.b64').read_bytes()))
(runtime/'build_integrated_runtime.py').write_bytes(recipe)
(runtime/'finish_integrated_runtime.py').write_bytes(Path(__file__).read_bytes())
(runtime/'original-build-v3.py').write_bytes((P/'build_integrated_runtime_v3.py').read_bytes())
(runtime/'integrated.mk').write_bytes((PRE/'integrated.mk').read_bytes())
for name,source in [('dependencies.json',D/'receipt.json'),('atomic-dependency.json',A/'receipt.json'),
 ('atomic-copyright-provenance.json',A/'copyright-provenance.json'),
 ('native-controls-reused.json',PRE/'native-controls-reused.json'),
 ('native-net-controls-reused.json',PRE/'native-net-controls-reused.json'),
 ('prior-build-qualification.json',O/'prior-build-qualification.json'),('zstd-dependency.json',Z/'receipt.json')]:
 (runtime/name).write_bytes(source.read_bytes())
deps=json.loads((D/'receipt.json').read_text())
licenses=runtime/'licenses';licenses.mkdir()
shutil.copyfile(A/'COPYRIGHT',licenses/'libatomic1.copyright')
for name in ['libslirp0','libglib2.0-0t64','libpcre2-8-0']:
 original=D/'root/usr/share/doc'/name/'copyright';assert original.is_file();shutil.copyfile(original,licenses/(name+'.copyright'))
for name,original in [('zstd.LICENSE',Z/'LICENSE'),('zstd.COPYING',Z/'COPYING'),
 ('libevdev.COPYING',Path(deps['libevdev']['root'])/'COPYING')]:shutil.copyfile(original,licenses/name)
assert git('rev-parse','HEAD')==COMMIT and git('rev-parse','HEAD^{tree}')==TREE and not git('status','--porcelain')
xmanifest=json.loads((PRE/'native-source/source-manifest.json').read_text())
files=[]
for path in sorted(runtime.rglob('*')):
 if path.is_file():
  item={'path':path.relative_to(runtime).as_posix(),'bytes':path.stat().st_size,'sha256':sha(path.read_bytes())}
  if path.is_symlink():item['symlink_target']=os.readlink(path)
  files.append(item)
manifest={'schema':'p1-integrated-native-runtime-v1','skrillex_commit':COMMIT,'skrillex_tree':TREE,'exoboot_source':xmanifest,
 'source_bundle_sha256':sha((P/'source.bundle').read_bytes()),'compiler_sha256':sha(CC.read_bytes()),
 'base_egl_manifest_sha256':sha((E/'runtime/MANIFEST.json').read_bytes()),
 'base_virgl_manifest_sha256':sha((V/'runtime/MANIFEST.json').read_bytes()),
 'host_net_compile_scope':'original replay_net.c compiled separately from CPU fixed-cache forced includes; no source patch or suppressed diagnostic',
 'features_compiled':['virtio-net/libslirp','virtio-gpu/VirGL','native-output-owner','virtio-input/libevdev','native-Zstd/ELF-loader'],
 'native_source_cpu_gate':'fe7 MOVAPS/PSRLQ/PSLLQ/ORPS and existing SIMD suites under qemu-aarch64',
 'controls_scope':'ARM64 CPU/input/net/loader regressions, CLI and one original-kernel entry slice; no cold boot or native display/device execution',
 'historical_fixture_correction':'Explicit --cmdline without nokaslr replaces an incorrect test of the unchanged default command line',
 'original_kernel_unchanged':True,'guest_modified':False,'physical_execution':False,
 'commands':commands,'prior_build_commands':prior,'files':files}
(runtime/'MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n')
(runtime/'SHA256SUMS').write_text(''.join(sha(p.read_bytes())+'  '+p.relative_to(runtime).as_posix()+'\n' for p in sorted(runtime.rglob('*')) if p.is_file() and not p.is_symlink()))
stream=io.BytesIO()
with tarfile.open(fileobj=stream,mode='w',format=tarfile.USTAR_FORMAT) as t:
 for path in sorted(runtime.rglob('*')):
  if path.is_dir():continue
  entry=tarfile.TarInfo(path.relative_to(runtime).as_posix());entry.mtime=0
  if path.is_symlink():entry.type=tarfile.SYMTYPE;entry.linkname=os.readlink(path);entry.mode=0o777;t.addfile(entry)
  else:
   data=path.read_bytes();entry.size=len(data);entry.mode=0o755 if os.access(path,os.X_OK) else 0o644;t.addfile(entry,io.BytesIO(data))
data=gzip.compress(stream.getvalue(),9,mtime=0);archive=O/'integrated-runtime-arm64-addon.tar.gz';archive.write_bytes(data)
receipt={'archive':str(archive),'bytes':len(data),'sha256':sha(data),'binary_bytes':binary.stat().st_size,'binary_sha256':sha(binary.read_bytes()),
 'manifest_sha256':sha((runtime/'MANIFEST.json').read_bytes()),'checksums_sha256':sha((runtime/'SHA256SUMS').read_bytes()),
 'skrillex_commit':COMMIT,'skrillex_tree':TREE,'exoboot_commit':xmanifest['commit'],'physical_execution':False}
save('bundle-receipt.json',receipt);print(json.dumps(receipt),flush=True)
