#!/usr/bin/env python3
"""Exact private ARM64 integrated runner; no physical device execution."""
from pathlib import Path, PurePosixPath
import base64,gzip,hashlib,io,json,os,shutil,struct,subprocess,sys,tarfile
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
P=B/'p1-integrated-runtime-20261218-v1'
S=P/'source'
O=P/'build-reproduction-v4';O.mkdir(exist_ok=False)
E=B/'p1-host-egl-probe-20261218-v1/build-v2'
V=B/'p1-host-virgl-probe-20261218-v1/build-v1'
N=B/'p1-native-egloutput-probe-20261218-v5'
D=B/'p1-integrated-deps-20261218-v2'
Z=B/'p1-host-zstd-20261218-v1/build-v2'
A=B/'p1-integrated-atomic-20261218-v1'
COMMIT='d664a40d456fafca979ea6f6ea6b8cac2b570455'
TREE='bd9747e03e92d9575ef713c29204a0d85b8939ad'
CC=Path('/usr/bin/aarch64-linux-gnu-gcc')
def sha(b):return hashlib.sha256(b).hexdigest()
def git(repo,*args):return subprocess.check_output(['git','-C',str(repo),*args],text=True).strip()
def save(name,data): (O/name).write_text(json.dumps(data,indent=2)+'\n')
assert git(S,'rev-parse','HEAD')==COMMIT and git(S,'rev-parse','HEAD^{tree}')==TREE
assert not git(S,'status','--porcelain')
assert sha(CC.read_bytes())=='50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603'
donor=B/'p1-gpu-runner-20261218-v3/source'
donor_before=[git(donor,'rev-parse','HEAD'),git(donor,'status','--porcelain')]
commands=[]
def run(name,args,expected=0,cwd=S,timeout=180,env=None):
 argv=[str(a) for a in args]
 r=subprocess.run(argv,cwd=cwd,env=env,capture_output=True,timeout=timeout)
 (O/(name+'.stdout')).write_bytes(r.stdout);(O/(name+'.stderr')).write_bytes(r.stderr)
 commands.append({'name':name,'argv':argv,'cwd':str(cwd),'exit_code':r.returncode,'stdout_sha256':sha(r.stdout),'stderr_sha256':sha(r.stderr)})
 save('commands.json',commands);print(json.dumps({'name':name,'exit_code':r.returncode}),flush=True)
 if r.returncode!=expected:raise RuntimeError(name+' unexpected status '+str(r.returncode)+': '+r.stderr[-1500:].decode(errors='replace'))
 return r
for folder,digest in [(E/'runtime','291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d'),(V/'runtime','b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87'),(N/'runtime','4a36afbdaf83a83a0b36783b3e626707eaf26a63aa6e5770f8824a5be01e9057')]:
 m=folder/'MANIFEST.json';assert sha(m.read_bytes())==digest
 for item in json.loads(m.read_text())['files']:assert sha((folder/item['path']).read_bytes())==item['sha256']
deps=json.loads((D/'receipt.json').read_text())
atomic=json.loads((A/'receipt.json').read_text())
deps['net_libraries'].append(atomic['library'])
for item in deps['net_libraries']:assert sha(Path(item['path']).read_bytes())==item['sha256']
evdev=Path(deps['libevdev']['archive']);assert sha(evdev.read_bytes())==deps['libevdev']['sha256']
assert sha((Z/'lib/libzstd.a').read_bytes())=='64ee462b5101d7aa1f74b4061316c8771989f4a9d5ce0181942ad762ef9bef6f'
def unpack(data,digest,directory):
 assert sha(data)==digest;directory.mkdir()
 with tarfile.open(fileobj=io.BytesIO(data),mode='r:gz') as t:
  for m in t:
   p=PurePosixPath(m.name)
   assert m.isfile() and not p.is_absolute() and '..' not in p.parts
   q=directory/Path(*p.parts);q.parent.mkdir(parents=True,exist_ok=True);q.open('xb').write(t.extractfile(m).read())
native_data=base64.b64decode((P/'native-source.b64').read_bytes())
X=O/'native-source';unpack(native_data,'670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19',X)
xmanifest=json.loads((X/'source-manifest.json').read_text())
assert xmanifest['commit']=='9d8d0e68abaf08244226405255348e5a50bc61e0'
for item in xmanifest['files']:assert sha((X/item['path']).read_bytes())==item['sha256']
nv=O/'nvgldemo';drm=O/'drm-headers'
unpack((N/'runtime/nvgldemo-mit-sources-v1.tgz').read_bytes(),'81c82e4d4ccdbeb6fbe83cf0a4450dfcca7517e09205746a6c3004abc5b13746',nv)
unpack((N/'runtime/libdrm-headers-only-v1.tgz').read_bytes(),'81be549120f3b470e7a46a91065387c746f9f726c3647e8fdf6eb82fd36a3fff',drm)
pkg=E.parent/'packages/libgles-dev_1.4.0-1_arm64.deb'
assert sha(pkg.read_bytes())=='eff08d1b443dd36d30b908d0122c8085319445d190040db1ff50eb244a28fb3a'
gles=O/'gles-headers';gles.mkdir()
proc=subprocess.Popen(['dpkg-deb','--fsys-tarfile',str(pkg)],stdout=subprocess.PIPE)
with tarfile.open(fileobj=proc.stdout,mode='r|') as t:
 for m in t:
  n=m.name.removeprefix('./')
  if m.isfile() and n.startswith(('usr/include/GLES2/','usr/include/GLES3/')) and n.endswith('.h'):
   q=gles/Path(n).relative_to('usr/include');q.parent.mkdir(parents=True,exist_ok=True);q.write_bytes(t.extractfile(m).read())
assert proc.wait()==0
U=next((V/'source').glob('virglrenderer-*'))
includes=[V/'dependencies/usr/include',E/'include',U/'src',V/'build/src',S/'include',S/'tools/virgl',S/'tools/linux',X]
netlib=D/'net-lib'
libpaths=[netlib,Path(atomic['library']['path']).parent,V/'runtime/lib',E/'runtime/lib']
linkpaths=['-Wl,-rpath-link,'+str(p) for p in libpaths]
virgllibs=[V/'runtime/lib/libvirglrenderer.so.1',V/'runtime/lib/libepoxy.so.0',E/'runtime/lib/libEGL.so.1',E/'runtime/lib/libGLESv2.so.2']+linkpaths+['-ldl','-lm']
slirplibs=[netlib/'libslirp.so.0']+linkpaths
common=['make','-j2','CROSS_CC='+str(CC),'CC='+str(CC),'CFLAGS=-O2 -mcpu=cortex-a57 -mno-outline-atomics',
 'VIRGL_CPPFLAGS='+' '.join('-I'+str(p) for p in includes),'VIRGL_LDLIBS='+' '.join(str(p) for p in virgllibs),
 'SLIRP_CFLAGS=-I'+deps['slirp_headers'],'SLIRP_LIBS='+' '.join(str(p) for p in slirplibs),
 'LIBEVDEV_CFLAGS=-I'+deps['libevdev']['root'],'LIBEVDEV_LIBS='+str(evdev)+' -lm',
 'ZSTD_CFLAGS=-I'+str(Z/'include'),'ZSTD_LIBS='+str(Z/'lib/libzstd.a')]
run('compiler-identity',[CC,'--version'])
# The failed v1 stopped only at the private loader's missing libatomic.
# Reuse exact completed controls and native net binaries; production tree is unchanged.
previous=P/'build-v1';prior=json.loads((previous/'commands.json').read_text())
required=['build-native-controls','native-x64-system-sse-move','native-x64-system-sse-move-default','native-replay-input','native-linux-kernel-elf','build-native-net-controls']
reused=[]
for name in required:
 item=next(i for i in prior if i['name']==name);assert item['exit_code']==0
 for suffix in ['stdout','stderr']:assert sha((previous/(name+'.'+suffix)).read_bytes())==item[suffix+'_sha256']
 reused.append(item)
save('native-controls-reused.json',{'source_commit':COMMIT,'source_tree':TREE,'previous':str(previous),'commands':reused})
qemu=['qemu-aarch64','-cpu','cortex-a57',E/'runtime/lib/ld-linux-aarch64.so.1','--inhibit-cache','--library-path',':'.join(str(p) for p in libpaths)]
prior_net=P/'build-v2';net_commands=json.loads((prior_net/'commands.json').read_text())
reused_net=[]
for name in ['native-replay-net','native-replay-net-sigpipe']:
 item=next(i for i in net_commands if i['name']==name);assert item['exit_code']==0
 for suffix in ['stdout','stderr']:assert sha((prior_net/(name+'.'+suffix)).read_bytes())==item[suffix+'_sha256']
 reused_net.append(item)
save('native-net-controls-reused.json',{'source_commit':COMMIT,'source_tree':TREE,'previous':str(prior_net),'commands':reused_net})
obj=O/'objects';obj.mkdir()
compat=O/'native-drm-headers-compat.h';compat.write_text('#include <xf86drmMode.h>\n#undef bool\n#undef true\n#undef false\n')
flags=[CC,'-std=gnu11','-O2','-mcpu=cortex-a57','-mno-outline-atomics','-Wall','-Wextra','-DEGL_NO_PLATFORM_SPECIFIC_TYPES=1','-DGL_GLEXT_PROTOTYPES=1','-DEGL_EGLEXT_PROTOTYPES=1','-DNVGLDEMO_HAS_DEVICE=1']
flags+=['-I'+str(p) for p in [gles,E/'include',drm/'include',drm/'include/libdrm',nv]+includes]
objects=[]
for name in ['nvgldemo_main','nvgldemo_parse','nvgldemo_shader','nvgldemo_math','nvgldemo_texture','nvgldemo_socket','nvgldemo_os_posix','nvgldemo_preswap','nvgldemo_cqueue','nvgldemo_win_egldevice']:
 output=obj/(name+'.o');prefix=['-include',compat] if name=='nvgldemo_win_egldevice' else []
 run('compile-'+name,flags+prefix+['-c',nv/(name+'.c'),'-o',output]);objects.append(output)
for name in ['native-output-device','native-virgl-presenter','native-presenter-geometry','replay-native-output']:
 output=obj/(name+'.o');run('compile-'+name,flags+['-Werror','-c',X/(name+'.c'),'-o',output]);objects.append(output)
# This native host adapter uses its own POSIX feature scope. CPU cache forced
# includes are unrelated to ReplayNet/Machine types and pre-load glibc feature
# macros before this original source defines POSIX. Compile its unchanged bytes
# separately, as in the passing native net controls; never suppress diagnostics.
host_net=obj/'replay_net.o'
run('compile-host-net-scope',[CC,'-std=c11','-O2','-Wall','-Wextra','-Werror','-Wpedantic',
 '-mcpu=cortex-a57','-mno-outline-atomics','-I'+str(S/'include'),'-I'+deps['slirp_headers'],
 '-c',S/'tools/linux/replay_net.c','-o',host_net])
objects.append(host_net)
makefile=O/'integrated.mk' 
makefile.write_text('''$(BUILD_DIR)/aarch64/linux_direct16: tools/linux/replay.c tools/linux/replay_budget.h tools/linux/replay_clock.h tools/linux/replay_fault_report.h $(REPLAY_PLATFORM) $(REPLAY_NET) $(REPLAY_GPU) $(REPLAY_INPUT) $(REPLAY_KERNEL_ZSTD) $(X64_TEST) $(LD16_FIXED) $(HEADERS) | $(BUILD_DIR)/aarch64
\t$(CROSS_CC) $(CPPFLAGS) $(SLIRP_CFLAGS) $(VIRGL_CPPFLAGS) $(LIBEVDEV_CFLAGS) $(ZSTD_CFLAGS) $(CFLAGS) $(PEDANTIC) $(LD16_NATIVE_FLAGS) -DSKR_REPLAY_NET_USER -DSKR_REPLAY_GPU_VIRGL -DSKR_REPLAY_INPUT_EVDEV -DSKR_REPLAY_KERNEL_ZSTD -DSKR_REPLAY_HOST_OUTPUT $(filter-out tools/linux/replay_net.c,$(filter %.c,$^)) $(NATIVE_OBJECTS) $(LDFLAGS) -pthread -Wl,--gc-sections $(SLIRP_LIBS) $(VIRGL_LDLIBS) $(LIBEVDEV_LIBS) $(ZSTD_LIBS) -o "$@"
''')
run('build-integrated-runtime',common+['-f','Makefile','-f',makefile,'NATIVE_OBJECTS='+' '.join(str(p) for p in objects),'build/aarch64/linux_direct16'],timeout=240)
runtime=O/'runtime';(runtime/'bin').mkdir(parents=True);(runtime/'lib').mkdir()
binary=runtime/'bin/linux_direct16';shutil.copyfile(S/'build/aarch64/linux_direct16',binary);binary.chmod(0o755)
for item in deps['net_libraries']:
 original=Path(item['path']);target=runtime/'lib'/original.name;shutil.copyfile(original,target)
 (runtime/'lib'/item['soname']).symlink_to(target.name)
qemu=['qemu-aarch64','-cpu','cortex-a57',E/'runtime/lib/ld-linux-aarch64.so.1','--inhibit-cache','--library-path',str(runtime/'lib')+':'+str(V/'runtime/lib')+':'+str(E/'runtime/lib')]
run('runtime-elf',['aarch64-linux-gnu-readelf','-h','-d',binary])
run('runtime-loader-list',qemu+['--list',binary])
run('runtime-cli-help',qemu+[binary,'--invalid-option'],2)
sys.path.insert(0,str(S/'tests'))
import linux_replay_cli as ordinary
import linux_kernel_zstd_cli as fixtures
kernel=O/'synthetic-bzImage';initrd=O/'synthetic-initrd';kernel.write_bytes(ordinary.image());initrd.write_bytes(b'I')
def cli(name,kernel_path,options,budget='200',ram='64',expected=3):
 return run(name,qemu+[binary,kernel_path,initrd,ram,budget,'native']+options,expected,timeout=60)
r=cli('native-default-serial',kernel,[]);assert r.stdout==b'cI' and b'native-kernel-zstd library=' not in r.stderr
r=cli('native-extended-budget',kernel,['--extended-boot-budget','--max-calls=1100000'],budget='8000000000');assert r.stdout==b'cI'
cli('native-refuse-implicit-budget',kernel,[],budget='8000000000',expected=2)
cli('native-refuse-unbound-output',kernel,['--gpu-output=720x1280:90'],expected=2)
r=cli('native-invalid-output-cleanup',kernel,['--gpu-virgl=gl','--gpu-output=invalid'],expected=2);assert not r.stdout and b'Cannot open explicitly selected native GPU output' in r.stderr
elf=fixtures.elf_fixture();frame=fixtures.compressor()(elf);payload=frame+struct.pack('<I',len(elf));encoded=fixtures.bz_fixture(payload)
kernel.write_bytes(encoded)
for suffix,ram,extra in [('normal','64',[]),('profile16','1536',['--profile16'])]:
 r=cli('native-zstd-elf-'+suffix,kernel,['--native-kernel-zstd','--cmdline=ZSTD nokaslr']+extra,ram=ram)
 assert r.stdout==b'EZIBCD\0'
 for label,blob in [(b'bzimage',encoded),(b'payload',payload),(b'elf',elf)]:assert label+b'-sha256='+sha(blob).encode() in r.stderr
 assert r.stderr.count(b'native-kernel-zstd load=')==4
cli('native-refuse-missing-nokaslr',kernel,['--native-kernel-zstd','--cmdline=console=ttyS0'],expected=2)
kernel.write_bytes(fixtures.bz_fixture(frame[:-1]+struct.pack('<I',len(elf))))
cli('native-refuse-truncated-zstd',kernel,['--native-kernel-zstd','--cmdline=nokaslr'],expected=2)
# No second cold boot: one bounded native-entry slice of the unchanged original.
stock=B/'p1-stock-gpu-prepared-20261218-v1'
kernels=[p for p in stock.rglob('vmlinuz-6.8.0-151-generic') if p.is_file() and sha(p.read_bytes())=='fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be']
assert kernels
r=cli('native-original-kernel-entry',kernels[0],['--native-kernel-zstd','--cmdline=console=ttyS0 nokaslr','--max-calls=1'],budget='1000',ram='1536',expected=3)
assert b'native-kernel-zstd library=1.5.7' in r.stderr and b'bzimage-sha256=fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be' in r.stderr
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
(runtime/'preflight-bzImage').write_bytes(ordinary.image())
(runtime/'preflight-initrd').write_bytes(b'I')
(runtime/'run-linux-direct16.sh').write_text(launcher);(runtime/'run-linux-direct16.sh').chmod(0o755)
(runtime/'source.bundle').write_bytes((P/'source.bundle').read_bytes())
(runtime/'native-source.tgz').write_bytes(native_data)
(runtime/'build_integrated_runtime.py').write_bytes(Path(__file__).read_bytes())
(runtime/'integrated.mk').write_bytes(makefile.read_bytes())
(runtime/'dependencies.json').write_bytes((D/'receipt.json').read_bytes())
(runtime/'atomic-dependency.json').write_bytes((A/'receipt.json').read_bytes())
(runtime/'native-controls-reused.json').write_bytes((O/'native-controls-reused.json').read_bytes())
(runtime/'native-net-controls-reused.json').write_bytes((O/'native-net-controls-reused.json').read_bytes())
(runtime/'zstd-dependency.json').write_bytes((Z/'receipt.json').read_bytes())
licenses=runtime/'licenses';licenses.mkdir()
shutil.copyfile(A/'COPYRIGHT',licenses/'libatomic1.copyright')
for name in ['libslirp0','libglib2.0-0t64','libpcre2-8-0']:
 original=D/'root/usr/share/doc'/name/'copyright';assert original.is_file();shutil.copyfile(original,licenses/(name+'.copyright'))
for name,original in [('zstd.LICENSE',Z/'LICENSE'),('zstd.COPYING',Z/'COPYING'),('libevdev.COPYING',Path(deps['libevdev']['root'])/'COPYING')]:shutil.copyfile(original,licenses/name)
assert git(S,'rev-parse','HEAD')==COMMIT and not git(S,'status','--porcelain')
assert [git(donor,'rev-parse','HEAD'),git(donor,'status','--porcelain')]==donor_before
files=[]
for path in sorted(runtime.rglob('*')):
 if path.is_file():
  item={'path':path.relative_to(runtime).as_posix(),'bytes':path.stat().st_size,'sha256':sha(path.read_bytes())}
  if path.is_symlink():item['symlink_target']=os.readlink(path)
  files.append(item)
manifest={'schema':'p1-integrated-native-runtime-v1','skrillex_commit':COMMIT,'skrillex_tree':TREE,'exoboot_source':xmanifest,
 'source_bundle_sha256':sha((P/'source.bundle').read_bytes()),'compiler_sha256':sha(CC.read_bytes()),
 'base_egl_manifest_sha256':sha((E/'runtime/MANIFEST.json').read_bytes()),'base_virgl_manifest_sha256':sha((V/'runtime/MANIFEST.json').read_bytes()),
 'host_net_compile_scope':'original replay_net.c is compiled separately from CPU fixed-cache forced includes; no source patch or suppressed warning',
 'features_compiled':['virtio-net/libslirp','virtio-gpu/VirGL','native-output-owner','virtio-input/libevdev','native-Zstd/ELF-loader'],
 'native_source_cpu_gate':'fe7 MOVAPS/PSRLQ/PSLLQ/ORPS and existing SIMD suites under qemu-aarch64',
 'controls_scope':'ARM64 CPU/input/net/loader regressions and CLI, one original-kernel entry slice; no cold boot, no native display/device execution',
 'original_kernel_unchanged':True,'guest_modified':False,'physical_execution':False,'donor_unchanged':True,'commands':commands,'files':files}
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
 'manifest_sha256':sha((runtime/'MANIFEST.json').read_bytes()),'skrillex_commit':COMMIT,'skrillex_tree':TREE,'exoboot_commit':xmanifest['commit'],'physical_execution':False}
save('bundle-receipt.json',receipt);print(json.dumps(receipt),flush=True)
