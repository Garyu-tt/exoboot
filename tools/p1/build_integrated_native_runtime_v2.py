#!/usr/bin/env python3
"""Private ARM64 v2 builder. Qualification is default; packaging is explicit.
No device access or whole-guest boot. Supply an already frozen source checkout.
"""
from pathlib import Path, PurePosixPath
import argparse,base64,gzip,hashlib,io,json,os,resource,shlex,shutil,struct,subprocess,sys,tarfile,tempfile
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
sys.dont_write_bytecode=True
from native_source_archive import unpack_native_source
for variable in ['QEMU_LOG','QEMU_STRACE','LD_PRELOAD','LD_AUDIT']:
 os.environ.pop(variable,None)
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--source',required=True,type=Path)
parser.add_argument('--commit',required=True)
parser.add_argument('--tree',required=True)
parser.add_argument('--source-bundle',required=True,type=Path)
parser.add_argument('--source-bundle-sha256',required=True)
parser.add_argument('--native-source-archive',type=Path,
 help='explicit immutable Exoboot native-source export; otherwise retain the original sealed archive')
parser.add_argument('--native-source-sha256',
 help='required with --native-source-archive; pin all exported native source bytes')
parser.add_argument('--output-dir',required=True,type=Path)
parser.add_argument('--compressed-base',type=Path,
 help='optional pinned immutable image for full host-reader byte verification')
parser.add_argument('--compressed-original-sha256',
 help='independently known original guest-image digest; required with --compressed-base')
parser.add_argument('--package',action='store_true',help='create final addon only after all gates pass')
parser.add_argument('--cpu-profile',choices=('conservative','experimental-amd64-v1'),default='conservative',
 help='explicit incomplete-ISA fault-finding profile; never a release capability claim')
parser.add_argument('--native-cache',choices=('direct','two-way','dense-two-way'),default='direct',
 help='explicit cache profile in the same 8 MiB arena; dense-two-way requires fresh density controls')
parser.add_argument('--fixed-cache-diagnostics',action='store_true',
 help='opt-in version 2 dense-cache counters; requires experimental-amd64-v1 and dense-two-way')
parser.add_argument('--with-installed1280',action='store_true',
 help='compile the optional hosted 1280 MiB OS layout; the runtime still requires --installed1280')
parser.add_argument('--with-installed1216',action='store_true',
 help='compile the hosted 1216 MiB layout for replay with --installed1216')
parser.add_argument('--with-gpu-submits',action='count',default=0,
 help='compile successful SUBMIT_3D counters for one hosted layout with dense fixed-cache diagnostics')
args=parser.parse_args()
if args.with_installed1280 and args.with_installed1216:
 parser.error('select only one hosted layout')
for key in ('--with-installed1280','--with-installed1216'):
 if getattr(args,key[2:].replace('-','_')):
  matches=[word for word in sys.argv[1:] if word.startswith('--') and key.startswith(word)]
  if matches!=[key]:parser.error('specify '+key+' explicitly once')
if args.fixed_cache_diagnostics and (args.cpu_profile!='experimental-amd64-v1' or args.native_cache!='dense-two-way'):
 parser.error('--fixed-cache-diagnostics requires experimental-amd64-v1 and dense-two-way')
if args.with_installed1216 and not __debug__:
 parser.error('the existing builder assertions must be enabled for an installed1216 build')
if args.with_installed1280 and not __debug__:
 parser.error('the existing builder assertions must be enabled for an installed1280 build')
if args.with_gpu_submits:
 if (args.with_gpu_submits!=1 or not (args.with_installed1280 or args.with_installed1216) or not args.fixed_cache_diagnostics or
     args.cpu_profile!='experimental-amd64-v1' or args.native_cache!='dense-two-way'):
  parser.error('--with-gpu-submits requires one hosted layout, experimental-amd64-v1, dense-two-way and fixed-cache diagnostics')
 installed_option='--with-installed1280' if args.with_installed1280 else '--with-installed1216'
 for option in ('--with-gpu-submits',installed_option,'--fixed-cache-diagnostics','--cpu-profile','--native-cache'):
  selected=[word.partition('=')[0] for word in sys.argv[1:] if word.startswith('--') and option.startswith(word.partition('=')[0])]
  if selected!=[option]:parser.error('specify '+option+' explicitly once with --with-gpu-submits')
args.with_gpu_submits=bool(args.with_gpu_submits)
diagnostics=None
if args.fixed_cache_diagnostics or args.with_installed1280 or args.with_installed1216:
 import fixed_cache_diagnostics as fixed_diagnostics
if bool(args.native_source_archive)!=bool(args.native_source_sha256):
 parser.error('--native-source-archive and --native-source-sha256 must be supplied together')
if args.native_source_sha256 and (len(args.native_source_sha256)!=64 or
 any(c not in '0123456789abcdef' for c in args.native_source_sha256)):
 parser.error('the native-source digest must be 64 lowercase hexadecimal characters')
if bool(args.compressed_base)!=bool(args.compressed_original_sha256):
 parser.error('--compressed-base and --compressed-original-sha256 must be supplied together')
if args.compressed_original_sha256 and (len(args.compressed_original_sha256)!=64 or
 any(c not in '0123456789abcdef' for c in args.compressed_original_sha256)):
 parser.error('the original digest must be 64 lowercase hexadecimal characters')
S=args.source.resolve();O=args.output_dir.resolve();O.mkdir(exist_ok=False)
M=O/'make'
SOURCE_BUNDLE=args.source_bundle.resolve()
NATIVE_SOURCE_B64=B/'p1-integrated-runtime-20261218-v1/native-source.b64'
COMMIT=args.commit;TREE=args.tree
assert len(COMMIT)==40 and len(TREE)==40
assert (S/'tools/linux/replay_rng_seed.c').is_file()
assert 'REPLAY_RNG_SEED' in (S/'Makefile').read_text()
assert (S/'tools/linux/replay_compressed_disk.c').is_file()
assert (S/'tools/linux/replay_code_fingerprint.h').is_file()
assert 'REPLAY_COMPRESSED_BLOCK' in (S/'Makefile').read_text()
E=B/'p1-host-egl-probe-20261218-v1/build-v2'
V=B/'p1-host-virgl-probe-20261218-v1/build-v1'
N=B/'p1-native-egloutput-probe-20261218-v5'
D=B/'p1-integrated-deps-20261218-v2'
Z=B/'p1-host-zstd-20261218-v1/build-v2'
A=B/'p1-integrated-atomic-20261218-v1'
CC=Path('/usr/bin/aarch64-linux-gnu-gcc')
CXX=Path('/usr/bin/aarch64-linux-gnu-g++')
def sha(b):return hashlib.sha256(b).hexdigest()
def file_sha(path):
 digest=hashlib.sha256()
 with path.open('rb') as stream:
  for block in iter(lambda:stream.read(1024*1024),b''):digest.update(block)
 return digest.hexdigest()
def git(repo,*args):return subprocess.check_output(['git','-c','safe.directory='+str(repo),'-C',str(repo),*args],text=True).strip()
def save(name,data): (O/name).write_text(json.dumps(data,indent=2)+'\n')
assert git(S,'rev-parse','HEAD')==COMMIT and git(S,'rev-parse','HEAD^{tree}')==TREE
assert not git(S,'status','--porcelain')
assert sha(CC.read_bytes())=='50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603'
assert sha(CXX.read_bytes())=='ceb85571c9e8f663044c52232059d1e0d32cbb0992e5d1651d0cfde2efc1e075'
donor=B/'p1-integrated-runtime-20261218-v1/source'
assert S!=donor.resolve()
assert sha(SOURCE_BUNDLE.read_bytes())==args.source_bundle_sha256
assert any(line.split()[0]==COMMIT for line in subprocess.check_output(['git','bundle','list-heads',str(SOURCE_BUNDLE)],text=True).splitlines())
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
def qualify_full_profile_gate(name,binary_name,markers):
 binary=M/'aarch64'/binary_name
 run('build-experimental-'+name,common+['CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags),
  'LDFLAGS='+' '.join(str(p) for p in cpu_libraries),binary],timeout=360)
 actual=run('experimental-'+name,['qemu-aarch64','-cpu','cortex-a57',binary],timeout=120)
 lines=actual.stdout.splitlines()
 if any(lines.count(marker)!=1 for marker in markers):
  raise RuntimeError('experimental '+name+' must pass every exact reference/native marker once')
 return {'name':name,'binary':str(binary),'binary_sha256':file_sha(binary),
  'required_markers':[marker.decode('ascii') for marker in markers],
  'cpu_flags':cpu_flags,'numeric_libraries':[str(p) for p in cpu_libraries]}
def qualify_amd64_divide_oracle():
 # This is a real host ISA oracle, separate from translated AArch64 execution.
 # Require fresh host libraries; the ARM archives cannot satisfy this gate.
 if os.uname().machine!='x86_64':
  raise RuntimeError('experimental divide oracle requires a native AMD64 host')
 host=O/'host-divide-controls';host.mkdir(exist_ok=False)
 libraries=[host/'libskrillex-x87-softfloat.a',host/'libskrillex-softfloat.a']
 binary=host/'x64-divide-fault'
 host_common=['make','-j2','BUILD_DIR='+str(host),'CC=/usr/bin/cc','CXX=/usr/bin/c++',
  'AR=/usr/bin/ar','CFLAGS=-O2','CXXFLAGS=-O2','CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags)]
 run('build-experimental-amd64-divide-libraries',host_common+libraries,timeout=360)
 run('build-experimental-amd64-divide-oracle',host_common+[
  'LDFLAGS='+' '.join(str(p) for p in libraries),binary],timeout=360)
 actual=run('experimental-amd64-divide-oracle',[binary],timeout=120)
 markers=[b'Native AMD64 DIV/IDIV oracle: cases=80 faults=56 vector=0 error=0 preserved operands PASS',
  b'DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS']
 if any(actual.stdout.splitlines().count(marker)!=1 for marker in markers):
  raise RuntimeError('experimental divide gate must pass the exact native AMD64 oracle and reference markers once')
 return {'name':'amd64-divide-oracle','runner_mode':'host-amd64-oracle-and-reference',
  'binary':str(binary),'binary_sha256':file_sha(binary),
  'required_markers':[marker.decode('ascii') for marker in markers],
  'cpu_flags':cpu_flags,'numeric_libraries':[str(p) for p in libraries]}
def qualify_amd64_lea_oracle(divide_gate):
 # Reuse only the fresh native libraries just qualified by the host divide gate.
 host=O/'host-divide-controls'
 libraries=[host/'libskrillex-x87-softfloat.a',host/'libskrillex-softfloat.a']
 if (os.uname().machine!='x86_64' or divide_gate.get('name')!='amd64-divide-oracle' or
     divide_gate.get('cpu_flags')!=cpu_flags or
     divide_gate.get('numeric_libraries')!=[str(p) for p in libraries]):
  raise RuntimeError('LEA oracle requires the matching fresh native AMD64 library gate')
 binary=host/'x64-lea-address'
 if binary.exists():raise RuntimeError('LEA host control already exists')
 library_hashes={str(p):file_sha(p) for p in libraries}
 run('build-experimental-amd64-lea-oracle',['make','-j2','BUILD_DIR='+str(host),
  'CC=/usr/bin/cc','CXX=/usr/bin/c++','AR=/usr/bin/ar','CFLAGS=-O2','CXXFLAGS=-O2',
  'CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags),
  'LDFLAGS='+' '.join(str(p) for p in libraries),binary],timeout=360)
 actual=run('experimental-amd64-lea-oracle',[binary],timeout=120)
 markers=[b'LEA address32/64 mode=0 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS',
  b'LEA native AMD64 oracle cases=2361 refusal/length controls=7 PASS']
 if any(actual.stdout.splitlines().count(marker)!=1 for marker in markers):
  raise RuntimeError('LEA gate must pass the exact native AMD64 oracle and reference markers once')
 if library_hashes!={str(p):file_sha(p) for p in libraries}:
  raise RuntimeError('LEA host libraries changed during qualification')
 return {'name':'amd64-lea-oracle','runner_mode':'host-amd64-oracle-and-reference',
  'binary':str(binary),'binary_sha256':file_sha(binary),
  'required_markers':[marker.decode('ascii') for marker in markers],
  'cpu_flags':cpu_flags,'numeric_libraries':[str(p) for p in libraries],
  'numeric_library_sha256':library_hashes}
def native_cache_profile(profile):
 if profile not in ('direct','two-way','dense-two-way'):
  raise ValueError('unknown native cache profile: '+profile)
 identity={'profile':profile,'flags':[] if profile=='direct' else ['-DSKR_X64_FIXED_CACHE_2WAY=1'],
  'slots':128,'arena_bytes':8*1024*1024,'slot_bytes':64*1024}
 if profile=='dense-two-way':
  identity.update(flags=identity['flags']+['-DSKR_X64_FIXED_CACHE_DENSE=1'],
   slots=1536,slot_bytes=4096,sets=768,code_bytes=6291456,
   overflow_offset=6291456,overflow_bytes=65536,overflow_cached=False,
   metadata_offset=6356992,metadata_entry_bytes=1096,metadata_bytes=1683456,
   victim_offset=8040448,victim_bytes=768,total_bytes=8041216,unused_bytes=347392)
 return identity
def require_cache_markers(name,stdout,markers):
 lines=stdout.splitlines()
 if any(lines.count(marker)!=1 for marker in markers):
  raise RuntimeError(name+' must pass every exact cache marker once')
def require_density_records(geometry,stdout):
 records=[json.loads(line) for line in stdout.splitlines() if line.startswith(b'{')]
 selected={}
 for key in ('native_all_slots','native_overflow'):
  matches=[record for record in records if key in record]
  if len(matches)!=1 or matches[0][key]!=geometry:
   raise RuntimeError('density '+geometry+' missing or duplicated '+key)
  selected[key]=matches[0]
 slots=1536 if geometry=='dense' else 128
 expected={'slots':slots,'hits':2*slots,'emitter_calls':slots,'syncs':slots}
 if any(selected['native_all_slots'].get(key)!=value for key,value in expected.items()):
  raise RuntimeError('density '+geometry+' did not execute all native slots')
 expected={'retired':113,'blocks':8,'hits':0 if geometry=='dense' else 7,
  'emitter_calls':16 if geometry=='dense' else 1,'syncs':8 if geometry=='dense' else 1}
 overflow=selected['native_overflow']
 if (any(overflow.get(key)!=value for key,value in expected.items()) or
     type(overflow.get('code_bytes')) is not int or not 4096<overflow['code_bytes']<=65536):
  raise RuntimeError('density '+geometry+' did not qualify native overflow')
 return selected
def qualify_dense_cache(identity):
 if identity!=native_cache_profile('dense-two-way'):
  raise ValueError('dense qualification requires the exact selected geometry')
 # A fresh output subtree and source-owned targets prevent reuse of old gates.
 # The separate source qualification owns comparison with a before-change
 # checkout; comparing this source with itself would not prove that property.
 directory=O/'dense-cache-controls';directory.mkdir(exist_ok=False)
 build=directory/'make';arm=build/'aarch64'
 profile_flags=cpu_flags or ['-DSKR_DIAGNOSTIC_TRACK_OS_XMM']
 arm_flags=['-mcpu=cortex-a57','-mno-outline-atomics','-mgeneral-regs-only',
  '-mstrict-align','-ffreestanding','-fno-builtin']
 flags=['-Iinclude','-Isource','-O2','-std=c11','-Wall','-Wextra','-Werror','-Wpedantic',
  '-D_GNU_SOURCE','-include','tests/x64_native_fixed_cache_config.h',
  '-DSKR_X64_FIXED_CACHE_2WAY=1','-DSKR_X64_SYSTEM_CANONICAL_PAIR','-UNDEBUG',
  '-ffunction-sections','-fdata-sections',*arm_flags,*profile_flags,'-static','-pthread','-Wl,--gc-sections']
 # Check every recorded offset/size against this checkout's actual C layout,
 # including sizeof(entry); the human-readable layout marker alone gives only
 # a total and cannot establish the location of metadata or replacement bytes.
 checks={'arena_bytes':'SKR_NATIVE_CODE_BARE_METAL_BYTES','slots':'SKR_X64_FIXED_CACHE_SLOTS',
  'slot_bytes':'SKR_X64_FIXED_CACHE_SLOT_BYTES','sets':'SKR_X64_FIXED_CACHE_SETS',
  'code_bytes':'SKR_X64_DENSE_CODE_BYTES','overflow_offset':'SKR_X64_DENSE_OVERFLOW_OFFSET',
  'overflow_bytes':'SKR_X64_DENSE_OVERFLOW_BYTES','metadata_offset':'SKR_X64_DENSE_METADATA_OFFSET',
  'metadata_entry_bytes':'sizeof(SkrX64FixedCacheEntry)','metadata_bytes':'SKR_X64_DENSE_METADATA_BYTES',
  'victim_offset':'SKR_X64_DENSE_VICTIM_OFFSET','victim_bytes':'SKR_X64_FIXED_CACHE_SETS',
  'total_bytes':'SKR_X64_DENSE_TOTAL_BYTES',
  'unused_bytes':'SKR_NATIVE_CODE_BARE_METAL_BYTES - SKR_X64_DENSE_TOTAL_BYTES'}
 layout=directory/'layout-identity.c';layout_object=directory/'layout-identity.o'
 layout.write_text('#include "x64_native_fixed_cache_dense.h"\n'+''.join(
  '_Static_assert(('+expression+') == '+str(identity[key])+', "'+key+'");\n'
  for key,expression in checks.items()))
 run('build-native-cache-density-identity',[CC,*flags,'-DSKR_X64_FIXED_CACHE_DENSE=1',
  '-c',layout,'-o',layout_object],timeout=60)
 binaries=[arm/('cache-density-'+suffix) for suffix in
  ('layout-wide','layout-dense','wide','dense')]
 run('build-native-cache-density',common+['BUILD_DIR='+str(build),
  'CPPFLAGS=-Iinclude -UNDEBUG','CFLAGS=-O2 '+' '.join(arm_flags),
  'STOCK_CPU_INIT_PROBE_FLAGS='+' '.join(profile_flags),*binaries],timeout=360)
 controls=[]
 def execute(name,binary,markers,geometry=None):
  actual=run('native-cache-'+name,['qemu-aarch64','-cpu','cortex-a57',binary],timeout=60)
  require_cache_markers(name,actual.stdout,markers)
  item={'name':name,'binary':str(binary),'binary_sha256':file_sha(binary),
   'required_markers':[marker.decode('ascii') for marker in markers]}
  if geometry:item['native_records']=require_density_records(geometry,actual.stdout)
  controls.append(item)
 execute('density-layout-wide',binaries[0],[b'Fixed cache wide layout: 128 x 65536, unchanged 8 MiB: PASS',
  b'Fixed cache density host model wide: emitted-byte identity and capacity: PASS'])
 execute('density-layout-dense',binaries[1],
  [('Fixed cache dense layout: %d bytes total, %d x %d, %d overflow, disjoint bounds: PASS'%
   (identity['total_bytes'],identity['slots'],identity['slot_bytes'],identity['overflow_bytes'])).encode('ascii'),
   b'Fixed cache density host model dense: emitted-byte identity and capacity: PASS'])
 for geometry,binary in zip(('wide','dense'),binaries[2:]):
  execute('density-'+geometry,binary,[
   ('Fixed cache density session '+geometry+': ownership, invalid bases, reset, caller field mutation: PASS').encode('ascii'),
   ('Fixed cache density native '+geometry+': capacity, overflow, sessions, reference equivalence: PASS').encode('ascii')],geometry)
 libraries=[arm/'libskrillex-x87-softfloat.a',arm/'libskrillex-softfloat.a']
 legacy=[('regression',[b'self-modifying immediate PASS']),
  ('prefix',[b'Fixed native cache prefix revalidation PASS',
   b'Prefix: warm executable PTE alias revalidates ADD-to-AND A-bit mutation PASS']),
  ('concurrent',[b'256 concurrent Native refusals + 256 Reference runs + lease reacquire PASS']),
  ('bounds',[b'null, misaligned and 2 overflowing arena bases rejected before code execution',
   b'valid run after all rejections PASS',
   b'32 cached hits without sync, simulated PE mismatch forces sync, 4 invalid hit requests refused'])]
 for geometry in ('wide','dense'):
  define=['-DSKR_X64_FIXED_CACHE_DENSE=1'] if geometry=='dense' else []
  for case,markers in legacy:
   name='density-'+geometry+'-'+case;binary=directory/name
   extra=[] if case=='bounds' else ['tests/x64_native_fixed_cache_arena.c']
   if case=='prefix':extra.append('-Wl,--wrap=skr_machine_ram_span')
   run('build-native-cache-'+name,[CC,*flags,*define,
    'tests/x64_native_fixed_cache_'+case+'.c',*extra,*prefix_sources,*libraries,'-o',binary],timeout=180)
   execute(name,binary,markers)
 return {'scope':'fresh AArch64 generated-code and layout controls under qemu-aarch64',
  'source_commit':COMMIT,'source_tree':TREE,'cpu_flags':profile_flags,'arm_flags':arm_flags,
  'layout_identity':{'source_sha256':file_sha(layout),'object_sha256':file_sha(layout_object),
   'checked_fields':list(checks)},
  'numeric_libraries':[{'path':str(path),'sha256':file_sha(path)} for path in libraries],
  'controls':controls,'physical_execution':False,'linux_boot':False,'performance_claim':False,
  'default_object_comparison_performed':False}
def write_qemu_wrapper(path,argv):
 path.write_text('#!/bin/sh\nexec '+shlex.join([str(part) for part in argv])+' "$@"\n')
 path.chmod(0o700)
 return path
def qualify_installed1280(run,prefix,kernel,folder,base,raw,original_sha,usage):
 return qualify_installed(run,prefix,kernel,folder,base,raw,original_sha,usage,1280)

def qualify_installed1216(run,prefix,kernel,folder,base,raw,original_sha,usage):
 return qualify_installed(run,prefix,kernel,folder,base,raw,original_sha,usage,1216)

def qualify_installed(run,prefix,kernel,folder,base,raw,original_sha,usage,mib):
 mapped,usable,at={1280:(1342177280,1341784064,'4df01000'),
                   1216:(1275068416,1274675200,'49f01000')}[mib]
 size=str(mib)
 label='installed'+size
 # Match the expanded S35 initrd's extent with synthetic bytes. No guest OS,
 # host display, real disk, host input, firmware or installer is involved.
 for text in (b'[--gpu-virgl=gl|gles]',b'[--gpu-output=HOST_OPTIONS]',b'[--native-kernel-zstd]',
              b'[--disk-zstd=BASE]',b'[--disk-cow=FILE --disk-cow-limit-mib=N]'):
  if usage.count(text)!=1:raise RuntimeError('missing installed graphics/disk option')
 init=folder/'installed-initrd';cow=folder/'installed.cow'
 with init.open('xb') as f:
  f.write(b'I');f.truncate(38792704)
 before={p:file_sha(p) for p in (init,base,raw,kernel)}
 def trial(name,opts,ram=size,disk=init,rc=2):
  return run('native-'+label+'-'+name,prefix+[kernel,disk,ram,'200','native']+opts,rc,timeout=60)
 select=['--'+label]
 io=['--disk-zstd='+str(base),'--disk-cow='+str(cow),'--disk-cow-limit-mib=128']
 common=['--graphics-boot-budget','--max-calls=1650000','--native-kernel-zstd','--cmdline=ZSTD nokaslr']
 refusals=[
  ('missing',io,size,init),('duplicate',select*2+io,size,init),
  ('mixed',select+['--profile16']+io,size,init),('ram',select+io,'1536',init),
  ('no-initrd',select+io,size,'-'),('raw-rw',select+['--disk-rw='+str(raw)],size,init),
  ('uncapped',select+io[:2],size,init),
  ('unbound-output',select+io+['--gpu-output=720x1280:90'],size,init)]
 if mib==1216:
  refusals.extend([('foreign-layout',['--installed1280']+io,size,init),
                   ('foreign-ram',select+io,'1280',init)])
 for name,options,ram,disk in refusals:
  result=trial(name,common+options,ram,disk)
  if result.stdout or result.stderr!=usage or os.path.lexists(cow):
   raise RuntimeError(label+' refusal failed: '+name)
 r=trial('zstd-cow',common+select+io,rc=3)
 layout=(f'hosted-layout={label} installer-capable=0 ram-mib={size} mapped={mapped} '
         f'e820-ram={usable} kernel={kernel.stat().st_size} initrd=38792704 initrd-at={at}').encode()
 if (r.stdout!=b'EvIBCD\0' or [line for line in r.stderr.splitlines() if line.startswith(b'hosted-layout=')]!=[layout]
     or b'profile=16 ' in r.stderr or b'virtio-blk mode=rw ' not in r.stderr
     or b'virtio-blk backend=zstd ' not in r.stderr or b' overlay-cap=134217728 ' not in r.stderr
     or b'original-sha256='+original_sha.encode() not in r.stderr or b'stop=guest halted' not in r.stderr
     or r.stderr.count(b'native-kernel-zstd load=')!=4 or not cow.is_file() or cow.is_symlink()
     or not 0<cow.stat().st_size<=128*1024*1024 or any(file_sha(p)!=v for p,v in before.items())):
  raise RuntimeError(label+' synthetic kernel/initrd/overlay control failed')
 return {'synthetic_initrd_sha256':before[init],'layout':layout.decode(),'cow_bytes':cow.stat().st_size,
         'gpu_opened':False,'whole_guest_boot':False,'physical_execution':False}
def guard_default_fixed_cache(stdout,installed1280=False,installed1216=False):
 # A false option must also reject externally injected #ifdef definitions,
 # response/preprocessed inputs and unknown forced headers in the real recipe.
 seen=0
 for line in stdout.decode('utf-8').replace('\\\n',' ').splitlines():
  words=shlex.split(line)
  if not words or words[0]!=str(CC):continue
  seen+=1
  if installed1280 and installed1216:
   raise RuntimeError('mixed hosted layouts')
  if not (installed1280 or installed1216) and any(
      'SKR_REPLAY_INSTALLED' in w or w.endswith(('replay_installed1280.c','replay_installed1216.c')) for w in words):
   raise RuntimeError('unexpected installed build input')
  if any('SKR_DIAGNOSTIC_FIXED_CACHE' in word or 'SKR_DIAGNOSTIC_GPU_SUBMITS' in word or
         word.startswith(('@','-Wp,','-imacros','-specs','--specs')) or
         word.endswith(('.i','.ii','.gch')) for word in words):
   raise RuntimeError('default runtime must not acquire the diagnostic ABI through compiler inputs')
  for index,word in enumerate(words):
   if word.startswith('-include') and (word!='-include' or index+1==len(words) or words[index+1]!='tests/x64_native_fixed_cache_config.h'):
    raise RuntimeError('default runtime received an unknown forced include')
 if seen!=1:raise RuntimeError('default runtime requires one fresh expanded compiler command')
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
if args.native_source_archive:
 native_data=args.native_source_archive.read_bytes();native_digest=args.native_source_sha256
 native_source_mode='explicit-archive'
else:
 native_data=base64.b64decode(NATIVE_SOURCE_B64.read_bytes())
 native_digest='670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19'
 native_source_mode='legacy-default'
X=O/'native-source'
xmanifest=unpack_native_source(native_data,native_digest,X,allow_legacy=not args.native_source_archive)
if not args.native_source_archive:
 assert xmanifest['commit']=='9d8d0e68abaf08244226405255348e5a50bc61e0'
save('native-source-selection.json',{'mode':native_source_mode,'archive_sha256':native_digest,
 'commit':xmanifest['commit'],'tree':xmanifest['tree'],'files':xmanifest['files']})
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
common=['make','-j2','BUILD_DIR='+str(M),'CROSS_CC='+str(CC),'CROSS_CXX='+str(CXX),'CC='+str(CC),'CFLAGS=-O2 -mcpu=cortex-a57 -mno-outline-atomics',
 'VIRGL_CPPFLAGS='+' '.join('-I'+str(p) for p in includes),'VIRGL_LDLIBS='+' '.join(str(p) for p in virgllibs),
 'SLIRP_CFLAGS=-I'+deps['slirp_headers'],'SLIRP_LIBS='+' '.join(str(p) for p in slirplibs),
 'LIBEVDEV_CFLAGS=-I'+deps['libevdev']['root'],'LIBEVDEV_LIBS='+str(evdev)+' -lm',
 'ZSTD_CFLAGS=-I'+str(Z/'include'),'ZSTD_LIBS='+str(Z/'lib/libzstd.a')]
run('compiler-identity',[CC,'--version'])
run('cxx-compiler-identity',[CXX,'--version'])
cpu_flags=[];cpu_libraries=[];continuation_gates=[]
cache_identity=native_cache_profile(args.native_cache)
cache_flags=cache_identity['flags']
if args.cpu_profile=='experimental-amd64-v1':
 run('verify-original-stock-cpu-init',[sys.executable,'-B',S/'docs/evidence/p1-stock-loader-cpu-init-20261218/verify_fixture.py'],timeout=30)
 cpu_flags=['-DSKR_DIAGNOSTIC_TRACK_OS_XMM','-DSKR_DIAGNOSTIC_X87_SOFTFLOAT',
  '-DSKR_DIAGNOSTIC_SSE_SOFTFLOAT','-DSKR_DIAGNOSTIC_SSE_UNMASKED','-DSKR_DIAGNOSTIC_PROBE_AMD64_V1']
 cpu_libraries=[M/'aarch64/libskrillex-x87-softfloat.a',M/'aarch64/libskrillex-softfloat.a']
 run('build-experimental-cpu-libraries',common+cpu_libraries,timeout=360)
 run('build-experimental-stock-isa',common+['CPPFLAGS=-Iinclude '+' '.join(cpu_flags),
  'LDFLAGS='+' '.join(str(p) for p in cpu_libraries),M/'aarch64/x64-stock-isa-gate'],timeout=360)
 actual=run('experimental-stock-isa',['qemu-aarch64','-cpu','cortex-a57',M/'aarch64/x64-stock-isa-gate'],timeout=120)
 assert b'"cpuid_1_edx":"0780a171"' in actual.stdout and b'"rejected":false' in actual.stdout
 # The old classifier seeds usable bits from CPUID. The original loader's
 # vendor/raw/active initialization must independently reach its ISA check.
 # Build both profiles with the target-owned flags; do not pass probe flags
 # globally, as the default witness must retain the conservative identity.
 run('build-original-stock-cpu-init',common+[M/'aarch64/x64-stock-cpu-init',M/'aarch64/x64-stock-cpu-init-probe'],timeout=360)
 for suffix,binary_name in [('default','x64-stock-cpu-init'),('probe','x64-stock-cpu-init-probe')]:
  actual=run('original-stock-cpu-init-'+suffix,['qemu-aarch64','-cpu','cortex-a57',M/'aarch64'/binary_name],timeout=60)
  if b'Original loader vendor/raw/active/ISA path: PASS' not in actual.stdout.splitlines():
   raise RuntimeError('original stock loader CPU initializer gate did not pass: '+suffix)
 # Intel vendor dispatch reaches kernel MSR probes. Qualify rejected MSRs as
 # guest #GP(0), including recovery, with the exact experimental struct flags.
 msr_control=M/'aarch64/x64-system-syscall'
 run('build-experimental-msr-gp',common+['CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags),
  'LDFLAGS='+' '.join(str(p) for p in cpu_libraries),msr_control],timeout=360)
 actual=run('experimental-msr-gp',['qemu-aarch64','-cpu','cortex-a57',msr_control],timeout=120)
 lines=actual.stdout.splitlines()
 msr_marker=b'MSR #GP(0): 84 atomic refusals, 7 CPL0/CPL3 frame/IRET recoveries, widths and bounded nesting: PASS'
 if lines.count(msr_marker)!=2 or b'AMD64 system -> AArch64 -> guest WRMSR, SYSCALL and SYSRETQ: PASS' not in lines:
  raise RuntimeError('experimental MSR gate must pass both reference and AArch64 execution')
 # Standard userspace and Mesa may use the legacy reciprocal instructions.
 # Require this exact profile in reference and generated AArch64 execution;
 # the doubled guest/fault totals prevent a skipped native path passing.
 reciprocal_control=M/'aarch64/x64-sse-approx'
 run('build-experimental-sse-reciprocal',common+['CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags),
  'LDFLAGS='+' '.join(str(p) for p in cpu_libraries),reciprocal_control],timeout=360)
 actual=run('experimental-sse-reciprocal',['qemu-aarch64','-cpu','cortex-a57',reciprocal_control],timeout=120)
 if b'Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS' not in actual.stdout.splitlines():
  raise RuntimeError('experimental reciprocal gate must pass both reference and AArch64 execution')
 # The public run-state ABI and exception/clock paths changed together. Build
 # every new control from this checkout with the full profile and fresh libs;
 # never reuse a default-layout or before-fix witness binary as qualification.
 for name,binary_name,markers in [
  ('pf-continuation','x64-pf-continuation',[
   b'Page-fault continuation reference: recovery and precise retry guards PASS',
   b'Page-fault continuation native: recovery and precise retry guards PASS']),
  ('user-general-protection','x64-user-gp',[
   b'CPL3 CLI/STI/HLT reference: precise #GP recovery, atomic refusal, fetch priority PASS',
   b'CPL3 CLI/STI/HLT native: precise #GP recovery, atomic refusal, fetch priority PASS']),
  ('privileged-general-protection','x64-privileged-gp',[
   b'CPL3 privileged reference: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS',
   b'CPL3 privileged native: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS']),
  ('user-port-general-protection','x64-user-io',[
   b'IN/OUT diagnostic absent-map #GP mode=0 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS',
   b'IN/OUT diagnostic absent-map #GP mode=1 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS']),
  ('divide-fault','x64-divide-fault',[
   b'DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS',
   b'DIV/IDIV #DE mode=1 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS']),
  ('lea-address','x64-lea-address',[
   b'LEA address32/64 mode=0 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS',
   b'LEA address32/64 mode=1 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS',
   b'LEA refusal/length controls=7 PASS; native AMD64 oracle unavailable on this host']),
  ('rep-movs-page','x64-movs-page',[
   b'MOVS page semantics: mode=0 checkpoints=1082 native=0 digest=ab80888ce08fb07c PASS',
   b'MOVS page semantics: mode=1 checkpoints=1082 native=0 digest=ab80888ce08fb07c PASS']),
  ('sse-address','x64-sse-address',[
   b'SSE address faults: native=0 atomic=2800 recovery=120 priority=160 PASS']),
  ('tsc-clock','x64-tsc-clock',[
   b'TSC clock reference: deterministic partition/wrap and precise provider controls PASS',
   b'TSC clock native: deterministic partition/wrap and precise provider controls PASS']),
  ('replay-host-clock','replay-host-clock',[
   b'Host monotonic replay reference: 5 guest HLT/provider controls PASS',
   b'Host monotonic replay native: 5 guest HLT/provider controls PASS',
   b'Host monotonic replay: coherent clocks, TSC offset, bounded HLT, exact retirement, explicit failures: PASS']),
  ('fault-report','linux-replay-fault-report',[
   b'Captured replay fault state, independent delivery record and status filtering: PASS']),
  ('code-fingerprint','linux-replay-code-fingerprint',[
   b'Code fingerprint: original ELF bytes, bounded executable window, no MMIO/A-D/state changes PASS'])]:
  continuation_gates.append(qualify_full_profile_gate(name,binary_name,markers))
 divide_gate=qualify_amd64_divide_oracle()
 continuation_gates.append(divide_gate)
 continuation_gates.append(qualify_amd64_lea_oracle(divide_gate))
 clock_fixture=M/'aarch64/linux-replay-host-clock-test'
 run('build-experimental-host-clock-cli',common+['CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags),
  'LDFLAGS='+' '.join(str(p) for p in cpu_libraries),clock_fixture],timeout=360)
# Fresh controls on this exact source. No old source's test result is relabeled.
controls=['x64-system-sse-move','x64-system-sse-move-default','x64-cet-disabled','replay-input',
          'linux-kernel-elf','virtio-mmio-endpoint','virtio-input','virtio-gpu',
          'replay-rng-seed','replay-stats']
if args.cpu_profile!='experimental-amd64-v1':controls.append('linux-replay-code-fingerprint')
run('build-native-controls',common+[M/'aarch64'/name for name in controls],timeout=360)
for name in controls:
 run('native-'+name,['qemu-aarch64','-cpu','cortex-a57',M/'aarch64'/name],timeout=120)
# Qualify the selected cache prefix/A-bit-alias path used by this runtime.
# The default remains the preserved direct-mapped build; two-way is explicit.
prefix=M/'native-cache-prefix'
prefix_sources=['source/usir.c','source/block_cache.c','source/x64_lift.c','source/x64_run.c',
 'source/machine.c','source/x64_mmu.c','source/x64_lapic.c','source/x64_interrupt.c',
 'source/x64_syscall.c','source/x64_cpuid.c','source/aarch64_emit.c','source/native_code.c']
if args.native_cache=='dense-two-way':
 cache_identity['qualification']=qualify_dense_cache(cache_identity)
if args.fixed_cache_diagnostics:
 diagnostics=fixed_diagnostics.build_controls(run,O,S,CC,cpu_flags,cpu_libraries,prefix_sources)
run('build-native-cache-prefix',[CC,'-Iinclude','-Isource','-O2','-std=c11',
 '-Wall','-Wextra','-Werror','-Wpedantic','-mcpu=cortex-a57','-mno-outline-atomics',
 '-mgeneral-regs-only','-mstrict-align','-D_GNU_SOURCE','-include',
 'tests/x64_native_fixed_cache_config.h','-ffreestanding','-fno-builtin',
 '-ffunction-sections','-fdata-sections','-static','-pthread','-Wl,--gc-sections',
 '-Wl,--wrap=skr_machine_ram_span','tests/x64_native_fixed_cache_prefix.c',
 'tests/x64_native_fixed_cache_arena.c']+cache_flags+prefix_sources+['-o',prefix],timeout=180)
run('native-cache-prefix',['qemu-aarch64','-cpu','cortex-a57',prefix],timeout=60)
block_controls=O/'block-controls'
run('build-native-compressed-block',common+['BUILD_DIR='+str(block_controls),'LDFLAGS=-static',
 block_controls/'replay-compressed-disk'],timeout=180)
run('native-compressed-block',['python3','-B',S/'tests/replay_compressed_disk.py',
 '--','qemu-aarch64','-cpu','cortex-a57',block_controls/'replay-compressed-disk'],timeout=120)
# The independently encoded malformed frames and injected I/O controls consume
# the final source through its public C API; the runtime gets no test hooks.
host_controls=O/'host-controls'
run('build-host-compressed-controls',['make','-j2','BUILD_DIR='+str(host_controls),
 host_controls/'libcompressed-independent.so',host_controls/'verify-compressed-disk'],timeout=120)
# These fixtures create FIFOs and Unix symlinks. Use the Linux filesystem even
# when the durable build output lives on WSL's /mnt/c (which cannot create FIFOs).
negative_root=Path(tempfile.mkdtemp(prefix='skr-compressed-negative-',dir='/tmp'))
negative_cases=negative_root/'cases'
save('compressed-negative-location.json',{'artifacts':str(negative_cases),'filesystem':'Linux /tmp'})
run('host-compressed-independent',['python3','-B',S/'tests/replay_compressed_disk_independent.py',
 '--library',host_controls/'libcompressed-independent.so','--artifacts',negative_cases,
 '--source-root',S],timeout=120)
shutil.copyfile(negative_cases/'result.json',O/'compressed-negative-result.json')
shutil.rmtree(negative_root)  # Only this newly created, successful test's files.
artifact_verification=None
if args.compressed_base:
 base=args.compressed_base.resolve()
 identity=lambda value:(value.st_dev,value.st_ino,value.st_size,value.st_mtime_ns,value.st_ctime_ns)
 base_before=identity(base.stat())
 checked=run('host-compressed-original-byte-digest',[host_controls/'verify-compressed-disk',
  base,args.compressed_original_sha256],timeout=180)
 artifact_verification=json.loads(checked.stdout)
 assert artifact_verification['all_guest_bytes_verified'] is True
 artifact_verification['container_sha256']=file_sha(base)
 assert identity(base.stat())==base_before
net_controls=M/'net-controls'
run('build-native-net-controls',common+['BUILD_DIR='+str(net_controls),net_controls/'replay-net',net_controls/'replay-net-sigpipe'],timeout=240)
qemu=['qemu-aarch64','-cpu','cortex-a57',E/'runtime/lib/ld-linux-aarch64.so.1','--inhibit-cache','--library-path',':'.join(str(p) for p in libpaths)]
for name in ['replay-net','replay-net-sigpipe']:
 run('native-'+name,qemu+[net_controls/name],timeout=120)
obj=O/'objects';obj.mkdir()
compat=O/'native-drm-headers-compat.h';compat.write_text('#include <xf86drmMode.h>\n#undef bool\n#undef true\n#undef false\n')
flags=[CC,'-std=gnu11','-O2','-mcpu=cortex-a57','-mno-outline-atomics','-Wall','-Wextra','-DEGL_NO_PLATFORM_SPECIFIC_TYPES=1','-DGL_GLEXT_PROTOTYPES=1','-DEGL_EGLEXT_PROTOTYPES=1','-DNVGLDEMO_HAS_DEVICE=1']
flags+=['-I'+str(p) for p in [gles,E/'include',drm/'include',drm/'include/libdrm',nv]+includes]
objects=[]
for name in ['nvgldemo_main','nvgldemo_parse','nvgldemo_shader','nvgldemo_math','nvgldemo_texture','nvgldemo_socket','nvgldemo_os_posix','nvgldemo_preswap','nvgldemo_cqueue','nvgldemo_win_egldevice']:
 output=obj/(name+'.o');prefix=['-include',compat] if name=='nvgldemo_win_egldevice' else []
 run('compile-'+name,flags+prefix+['-c',nv/(name+'.c'),'-o',output]);objects.append(output)
for name in ['native-output-device','native-virgl-presenter','native-presenter-geometry','replay-native-output']:
 submit_adapter=[fixed_diagnostics.SUBMIT_FLAG] if args.with_gpu_submits and name in fixed_diagnostics.SUBMIT_OBJECTS else []
 output=obj/(name+'.o');run('compile-'+name,flags+submit_adapter+['-Werror','-c',X/(name+'.c'),'-o',output]);objects.append(output)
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
installed_deps=('$(INSTALLED1280) ' if args.with_installed1280 else
                '$(INSTALLED1216) ' if getattr(args,'with_installed1216',False) else '')
makefile.write_text(f'''$(BUILD_DIR)/aarch64/linux_direct16: tools/linux/replay.c tools/linux/replay_budget.h tools/linux/replay_clock.h tools/linux/replay_fault_report.h {installed_deps}$(REPLAY_PLATFORM) $(REPLAY_NET) $(REPLAY_GPU) $(REPLAY_INPUT) $(REPLAY_KERNEL_ZSTD) $(REPLAY_COMPRESSED_BLOCK) $(X64_TEST) $(LD16_FIXED) $(HEADERS) | $(BUILD_DIR)/aarch64
\t$(CROSS_CC) $(CPPFLAGS) $(REPLAY_CPU_FLAGS) $(SLIRP_CFLAGS) $(VIRGL_CPPFLAGS) $(LIBEVDEV_CFLAGS) $(ZSTD_CFLAGS) $(CFLAGS) $(PEDANTIC) $(LD16_NATIVE_FLAGS) -DSKR_REPLAY_NET_USER -DSKR_REPLAY_GPU_VIRGL -DSKR_REPLAY_INPUT_EVDEV -DSKR_REPLAY_KERNEL_ZSTD -DSKR_REPLAY_HOST_OUTPUT $(filter-out tools/linux/replay_net.c,$(filter %.c,$^)) $(NATIVE_OBJECTS) $(REPLAY_CPU_LIBS) $(LDFLAGS) -pthread -Wl,--gc-sections $(SLIRP_LIBS) $(VIRGL_LDLIBS) $(LIBEVDEV_LIBS) $(ZSTD_LIBS) -o "$@"
''')
diagnostic_flags=[fixed_diagnostics.FLAG] if args.fixed_cache_diagnostics else []
installed_flags=([fixed_diagnostics.INSTALLED_FLAG] if args.with_installed1280 else
                 [fixed_diagnostics.INSTALLED1216_FLAG] if getattr(args,'with_installed1216',False) else [])
submit_flags=[fixed_diagnostics.SUBMIT_FLAG] if getattr(args,'with_gpu_submits',False) else []
integrated_compile=run('build-integrated-runtime',common+['-f','Makefile','-f',makefile,
 'REPLAY_CPU_FLAGS='+' '.join(cpu_flags+cache_flags+diagnostic_flags+installed_flags+submit_flags),'REPLAY_CPU_LIBS='+' '.join(str(p) for p in cpu_libraries),
 'NATIVE_OBJECTS='+' '.join(str(p) for p in objects),M/'aarch64/linux_direct16'],timeout=360)
if args.fixed_cache_diagnostics:
 fixed_diagnostics.compile_abi(fixed_diagnostics.expanded_compile(integrated_compile.stdout,CC,M/'aarch64/linux_direct16'),
  True,fixed_diagnostics.ABI_SOURCES,S,gpu_submits=args.with_gpu_submits)
else:guard_default_fixed_cache(integrated_compile.stdout,args.with_installed1280,args.with_installed1216)
installed_manifest={}
if args.with_installed1280 or args.with_installed1216:
 installed_manifest=fixed_diagnostics.installed_inputs(
  fixed_diagnostics.expanded_compile(integrated_compile.stdout,CC,M/'aarch64/linux_direct16'),
  args.with_installed1280,args.with_installed1216,S)
runtime=O/'runtime';(runtime/'bin').mkdir(parents=True);(runtime/'lib').mkdir()
binary=runtime/'bin/linux_direct16';shutil.copyfile(M/'aarch64/linux_direct16',binary);binary.chmod(0o755)
for item in deps['net_libraries']:
 original=Path(item['path']);target=runtime/'lib'/original.name;shutil.copyfile(original,target)
 (runtime/'lib'/item['soname']).symlink_to(target.name)
qemu=['qemu-aarch64','-cpu','cortex-a57',E/'runtime/lib/ld-linux-aarch64.so.1','--inhibit-cache','--library-path',str(runtime/'lib')+':'+str(V/'runtime/lib')+':'+str(E/'runtime/lib')]
if args.fixed_cache_diagnostics:
 diagnostics['provenance']=fixed_diagnostics.provenance(O,S,CC,commands,binary,
  cpu_libraries+[netlib/'libslirp.so.0',*virgllibs[:4],evdev,Z/'lib/libzstd.a'],
  objects,xmanifest,native_digest,libpaths,gpu_submits=args.with_gpu_submits)
 if args.with_gpu_submits:
  diagnostics['gpu_submits']=fixed_diagnostics.build_submit_controls(run,O,S,CC,binary,commands)
 diagnostics.update(installed_manifest)
 fixed_diagnostics.audit_compile_inputs(O,S,diagnostics,commands,installed1280=args.with_installed1280,
  installed1216=args.with_installed1216,gpu_submits=args.with_gpu_submits)
run('runtime-elf',['aarch64-linux-gnu-readelf','-h','-d',binary])
run('runtime-loader-list',qemu+['--list',binary])
usage=run('runtime-cli-help',qemu+[binary,'--invalid-option'],2)
if usage.stderr.count(b'[--installed1216]')!=int(args.with_installed1216):
 raise RuntimeError('installed1216 CLI selector differs from build intent')
if usage.stderr.count(b'[--installed1280]')!=int(args.with_installed1280):
 raise RuntimeError('installed1280 CLI selector differs from build intent')
if args.cpu_profile=='experimental-amd64-v1':
 # Exercise the linked runtime's actual optional CLI plus injected failures.
 # These private wrappers only prefix the real ELF with qemu; no guest output
 # or timing is supplied by a wrapper. The normal runtime remains opt-in.
 clock_wrappers=[]
 for label,prefix_argv in [('runtime',qemu+[binary]),
  ('fixture',['qemu-aarch64','-cpu','cortex-a57',clock_fixture])]:
  clock_wrappers.append(write_qemu_wrapper(O/('host-clock-'+label+'.sh'),prefix_argv))
 actual=run('experimental-host-clock-cli',[sys.executable,'-B',S/'tests/linux_replay_host_clock_cli.py',
  *clock_wrappers,'native'],timeout=180)
 clock_cli_markers=[b'Host monotonic CLI: opt-in/default, real guest I/O, bounded HLT, EINTR, timestamp/wait failures: PASS',
  b'Host monotonic CLI runner mode=native: PASS']
 if any(actual.stdout.splitlines().count(marker)!=1 for marker in clock_cli_markers):
  raise RuntimeError('integrated host-clock CLI controls did not pass exact native markers')
 continuation_gates.append({'name':'host-clock-cli','runner_mode':'native',
  'fixture_binary':str(clock_fixture),'fixture_binary_sha256':file_sha(clock_fixture),
  'runtime_binary_sha256':file_sha(binary),'required_markers':[m.decode('ascii') for m in clock_cli_markers]})
if not args.fixed_cache_diagnostics:
 run('native-runtime-stats-cli',['python3','-B',S/'tests/linux_replay_stats_cli.py','native']+qemu+[binary],timeout=180)
sys.path.insert(0,str(S/'tests'))
import linux_replay_cli as ordinary
import linux_kernel_zstd_cli as fixtures
kernel=O/'synthetic-bzImage';initrd=O/'synthetic-initrd';kernel.write_bytes(ordinary.image());initrd.write_bytes(b'I')
def cli(name,kernel_path,options,budget='200',ram='64',expected=3):
 return run(name,qemu+[binary,kernel_path,initrd,ram,budget,'native']+options,expected,timeout=60)
r=cli('native-default-serial',kernel,[]);assert r.stdout==b'cI' and b'native-kernel-zstd library=' not in r.stderr
# Native CLI attachment complements the actual VirtIO writes/FLUSH/reopen test.
sys.path.insert(0,str(S/'tools/linux'))
import pack_compressed_disk
block_cli=O/'compressed-cli';block_cli.mkdir()
raw=block_cli/'original.raw';base=block_cli/'base.skrz';cow=block_cli/'overlay.cow'
raw_bytes=bytes(65536)+bytes(range(256))*256+b'T'*512
raw.write_bytes(raw_bytes)
packed=pack_compressed_disk.pack(raw,base,expected=sha(raw_bytes))
base_hash=sha(base.read_bytes())
for suffix,options in [('ro',[]),('cow',['--disk-cow='+str(cow),'--disk-cow-limit-mib=1'])]:
 r=cli('native-compressed-'+suffix,kernel,['--disk-zstd='+str(base)]+options)
 assert r.stdout==b'cI' and b'backend=zstd' in r.stderr
 assert (b'virtio-blk mode=ro' if suffix=='ro' else b'virtio-blk mode=rw') in r.stderr
 assert packed['original_sha256'].encode() in r.stderr
cow_before=cow.read_bytes()
for index,options in enumerate([
 ['--disk-zstd='+str(base),'--disk-rw='+str(raw)],
 ['--disk-zstd='+str(base),'--disk-cow='+str(cow)],
 ['--disk-zstd='+str(base),'--disk-cow-limit-mib=1'],
 ['--disk-zstd='+str(base),'--disk-cow='+str(cow),'--disk-cow-limit-mib=0'],
 ['--disk-zstd='+str(base),'--disk-cow='+str(cow),'--disk-cow-limit-mib=1025'],
 ['--disk-zstd='+str(base),'--disk-zstd='+str(base)],
]):
 r=cli('native-compressed-refusal-'+str(index),kernel,options,expected=2)
 assert not r.stdout and cow.read_bytes()==cow_before
assert raw.read_bytes()==raw_bytes and sha(base.read_bytes())==base_hash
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
if args.with_installed1280:
 installed_manifest['installed1280_control']=qualify_installed1280(
  run,qemu+[binary],kernel,block_cli,base,raw,packed['original_sha256'],usage.stderr)
if args.with_installed1216:
 installed_manifest['installed1216_control']=qualify_installed1216(
  run,qemu+[binary],kernel,block_cli,base,raw,packed['original_sha256'],usage.stderr)
cli('native-refuse-missing-nokaslr',kernel,['--native-kernel-zstd','--cmdline=console=ttyS0'],expected=2)
kernel.write_bytes(fixtures.bz_fixture(frame[:-1]+struct.pack('<I',len(elf))))
cli('native-refuse-truncated-zstd',kernel,['--native-kernel-zstd','--cmdline=nokaslr'],expected=2)
# Fresh native host entropy: metadata only, no original-kernel execution.
seed_code=bytes.fromhex('48 8b be 50 02 00 00 ba f8 03 00 00 8b 47 08 ee 8b 47 0c ee f4')
def seed_capability(data):
 value=bytearray(data);struct.pack_into('<I',value,0x268,0x100)
 struct.pack_into('<4sIII',value,2816,b'LToP',16,16,0x80000009)
 return value
seeded=seed_capability(ordinary.image());seeded[3072:3072+len(seed_code)]=seed_code
kernel.write_bytes(seeded)
for suffix,ram,extra in [('normal','64',[]),('profile16','1536',['--profile16'])]:
 r=cli('native-seed-record-'+suffix,kernel,['--rng-seed-host']+extra,ram=ram)
 assert r.stdout==b'\x09\x20' and b'guest-gpr' not in r.stderr and b' rcx=' not in r.stderr
seeded_elf=fixtures.elf_fixture();offset=2*fixtures.MIB+0x90
seeded_elf[offset:offset+len(seed_code)]=seed_code
seed_frame=fixtures.compressor()(seeded_elf)
kernel.write_bytes(seed_capability(fixtures.bz_fixture(seed_frame+struct.pack('<I',len(seeded_elf)))))
for suffix,ram,extra in [('normal','64',[]),('profile16','1536',['--profile16'])]:
 r=cli('native-zstd-seed-record-'+suffix,kernel,['--native-kernel-zstd','--rng-seed-host','--cmdline=nokaslr']+extra,ram=ram)
 assert r.stdout==b'\x09\x20' and b'guest-gpr' not in r.stderr and b' rcx=' not in r.stderr
fingerprint_window=bytes.fromhex('49 0f 0b')+bytes(12)
fingerprinted=seed_capability(ordinary.image())
fingerprinted[3072:3072+len(fingerprint_window)]=fingerprint_window
kernel.write_bytes(fingerprinted)
for selected in [False,True]:
 options=['--rng-seed-host']+(['--code-fingerprint'] if selected else [])
 r=cli('native-code-fingerprint-'+str(int(selected)),kernel,options)
 assert not r.stdout
 assert all(word not in r.stderr for word in [b'guest-gpr',b'guest-xmm',b'guest-read',b'guest-bytes=',b' rcx='])
 if selected:
  assert b'window=15 length=15 complete=1 sha256='+sha(fingerprint_window).encode() in r.stderr
 else:assert b'guest-code-fingerprint' not in r.stderr
cli('native-refuse-duplicate-fingerprint',kernel,['--code-fingerprint','--code-fingerprint'],expected=2)
if args.cpu_profile=='experimental-amd64-v1':
 # Actual translated stores fault with host seed enabled. Explicit diagnostics
 # must remain bounded and opt-in in both guest RAM layouts; seed GPRs stay private.
 faulting=seed_capability(ordinary.image())
 fault_code=seed_code[:-1]+bytes.fromhex('48 8b 4f 10 48 8b 47 18 48 bb 00 00 00 00 00 40 00 00 48 89 0b')
 faulting[3072:3072+len(fault_code)]=fault_code;kernel.write_bytes(faulting)
 fault_prefixes=[b'fault-cpu ',b'fault-controls ',b'fault-access ',b'fault-tables ',
  b'fault-raw-last-interrupt ',b'fault-final-slice ']
 for suffix,ram,extra in [('normal','64',[]),('profile16','1536',['--profile16'])]:
  for selected in [False,True]:
   r=cli('native-final-fault-'+suffix+'-'+str(int(selected)),kernel,
    ['--rng-seed-host']+extra+(['--code-fingerprint'] if selected else []),ram=ram)
   if r.stdout!=b'\x09\x20' or b'stop=guest interrupt or segment fault' not in r.stderr:
    raise RuntimeError('integrated diagnostic fixture did not reach its real guest store fault')
   if any(sum(line.startswith(prefix) for line in r.stderr.splitlines())!=int(selected) for prefix in fault_prefixes):
    raise RuntimeError('integrated final fault diagnostics must be explicit and bounded')
   if any(word in r.stderr for word in [b'guest-gpr',b'guest-xmm',b'guest-read',b'guest-bytes=',b' rcx=']):
    raise RuntimeError('host-seeded final fault must not expose general register or operand dumps')
   if selected and b'fault-controls cr2=0000400000000000' not in r.stderr:
    raise RuntimeError('integrated final fault must retain the captured CR2 address')
 continuation_gates.append({'name':'integrated-final-fault','runner_mode':'native',
  'ram_mib':[64,1536],'host_seed_enabled':True,'explicit_diagnostics':[False,True],
  'runtime_binary_sha256':file_sha(binary),'fault_record_prefixes':[p.decode('ascii') for p in fault_prefixes]})
kernel.write_bytes(seed_capability(ordinary.image()))
for suffix,options in [('default',[]),('host-seed',['--rng-seed-host'])]:
 r=cli('native-package-preflight-'+suffix,kernel,options)
 assert r.stdout==b'cI'
diagnostic_manifest={}
if args.fixed_cache_diagnostics:
 # Preserve every ordinary stats CLI assertion, while checking its additional
 # adjacent v2 records instead of deleting output to reuse the legacy marker.
 diagnostics.update(fixed_diagnostics.runtime_controls(run,O,qemu,binary,ordinary.image))
 diagnostics['audit']=fixed_diagnostics.audit(O,S,COMMIT,TREE,diagnostics,commands,installed1280=args.with_installed1280,
  installed1216=args.with_installed1216,gpu_submits=args.with_gpu_submits)
 save('fixed-cache-diagnostics.json',diagnostics)
 save('fixed-cache-diagnostics-audit.json',diagnostics['audit'])
 diagnostic_manifest={'fixed_cache_diagnostics':diagnostics}
if not args.package:
 save('qualification-receipt.json',{'source_commit':COMMIT,'source_tree':TREE,'exoboot_source':xmanifest,
  'compiler_sha256':sha(CC.read_bytes()),'cxx_compiler_sha256':sha(CXX.read_bytes()),'binary':str(binary),'binary_sha256':sha(binary.read_bytes()),
  'commands':commands,'pass':True,'qualification_scope':'build and named unit controls only',
  'cpu_profile':args.cpu_profile,'cpu_profile_flags':cpu_flags,'native_cache':cache_identity,'cpu_baseline_release_qualified':False,'package_created':False,'whole_guest_boot':False,'physical_execution':False,
  'continuation_gates':continuation_gates,
  'compressed_artifact_verification':artifact_verification,
  'native_source_mode':native_source_mode,'native_source_archive_sha256':native_digest,
  'seed_or_seed_digest_logged':False,'core_dumps':False,**diagnostic_manifest,**installed_manifest,
  **({'with_installed1216':True} if args.with_installed1216 else {}),
  **({'with_gpu_submits':True} if args.with_gpu_submits else {})})
 if args.with_gpu_submits:
  fixed_diagnostics.audit_submit_binding(O,diagnostics,diagnostics['audit'],package=False)
 assert git(S,'rev-parse','HEAD')==COMMIT and not git(S,'status','--porcelain')
 assert [git(donor,'rev-parse','HEAD'),git(donor,'status','--porcelain')]==donor_before
 print(json.dumps({'build_and_unit_controls_passed':True,'cpu_profile':args.cpu_profile,'native_cache':cache_identity,'cpu_baseline_release_qualified':False,'package_created':False,'receipt':str(O/'qualification-receipt.json')}),flush=True)
 raise SystemExit(0)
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
(runtime/'preflight-bzImage').write_bytes(seed_capability(ordinary.image()))
(runtime/'preflight-initrd').write_bytes(b'I')
(runtime/'run-linux-direct16.sh').write_text(launcher);(runtime/'run-linux-direct16.sh').chmod(0o755)
(runtime/'source.bundle').write_bytes(SOURCE_BUNDLE.read_bytes())
(runtime/'native-source.tgz').write_bytes(native_data)
(runtime/'build_integrated_runtime.py').write_bytes(Path(__file__).read_bytes())
(runtime/'native_source_archive.py').write_bytes(Path(__file__).with_name('native_source_archive.py').read_bytes())
if args.fixed_cache_diagnostics or args.with_installed1280 or args.with_installed1216:
 (runtime/'fixed_cache_diagnostics.py').write_bytes(Path(__file__).with_name('fixed_cache_diagnostics.py').read_bytes())
if args.fixed_cache_diagnostics:
 (runtime/'fixed-cache-diagnostics-audit.json').write_bytes((O/'fixed-cache-diagnostics-audit.json').read_bytes())
(runtime/'integrated.mk').write_bytes(makefile.read_bytes())
(runtime/'dependencies.json').write_bytes((D/'receipt.json').read_bytes())
(runtime/'atomic-dependency.json').write_bytes((A/'receipt.json').read_bytes())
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
manifest={'schema':'p1-integrated-native-runtime-v2','skrillex_commit':COMMIT,'skrillex_tree':TREE,'exoboot_source':xmanifest,
 'native_source_mode':native_source_mode,'native_source_archive_sha256':native_digest,
 'cpu_profile':args.cpu_profile,'cpu_profile_flags':cpu_flags,'native_cache':cache_identity,'cpu_baseline_release_qualified':False,
 'continuation_gates':continuation_gates,
 'source_bundle_sha256':sha(SOURCE_BUNDLE.read_bytes()),'compiler_sha256':sha(CC.read_bytes()),'cxx_compiler_sha256':sha(CXX.read_bytes()),
 'base_egl_manifest_sha256':sha((E/'runtime/MANIFEST.json').read_bytes()),'base_virgl_manifest_sha256':sha((V/'runtime/MANIFEST.json').read_bytes()),
 'host_net_compile_scope':'original replay_net.c is compiled separately from CPU fixed-cache forced includes; no source patch or suppressed warning',
 'features_compiled':['virtio-net/libslirp','virtio-gpu/VirGL','native-output-owner','virtio-input/libevdev','native-Zstd/ELF-loader','Linux-SETUP_RNG_SEED','optional-host-runtime-statistics','indexed-Zstd-block-base','bounded-COW-overlay','early-host-input-release','optional-code-only-fingerprint','native-cache-prefix-revalidation','optional-host-monotonic-clock','bounded-final-fault-diagnostics'],
 'native_source_cpu_gate':'named SSE startup/default-profile and disabled-CET RDSSP controls plus selected-cache prefix/A-bit-alias and code-fingerprint units under qemu-aarch64; experimental profile also requires original loader CPU initializer default/probe gates, MSR recovery, privileged MOV CR/INVLPG #GP, DIV/IDIV #DE with a native AMD64 oracle, reciprocal, SSE address, page-fault continuation, TSC/replay-clock reference/native, integrated native clock CLI and bounded final-fault controls; not complete ISA qualification',
 'controls_scope':'fresh ARM64 CPU/MMIO/input/net/GPU/loader/seed/block units, independent malformed-container/I/O fixtures and synthetic CLI/Zstd/COW/fingerprint records; no whole-guest boot or device execution',
 'compressed_artifact_verification':artifact_verification,**diagnostic_manifest,
 'seed_or_seed_digest_logged':False,'core_dumps':False,
 'original_kernel_unchanged':True,'guest_modified':False,'physical_execution':False,'donor_unchanged':True,'commands':commands,'files':files,
 'build_arguments':vars(args)|{'source':str(args.source),'source_bundle':str(args.source_bundle),'output_dir':str(args.output_dir),
  'native_source_archive':str(args.native_source_archive) if args.native_source_archive else None,
  'compressed_base':str(args.compressed_base) if args.compressed_base else None}}
if args.fixed_cache_diagnostics:
 manifest['features_compiled'].append('optional-fixed-cache-diagnostics-v2')
else:
 # Keep the absent-feature manifest shape; the option is recorded only on.
 manifest['build_arguments'].pop('fixed_cache_diagnostics')
if args.with_installed1280:
 manifest['features_compiled'].append('optional-hosted-installed1280')
 manifest.update(installed_manifest)
else:
 manifest['build_arguments'].pop('with_installed1280')
if args.with_installed1216:
 manifest['features_compiled'].append('optional-hosted-installed1216')
 manifest.update(installed_manifest)
else:
 manifest['build_arguments'].pop('with_installed1216')
if args.with_gpu_submits:
 manifest['features_compiled'].append(fixed_diagnostics.SUBMIT_FEATURE)
else:
 manifest['build_arguments'].pop('with_gpu_submits')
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
receipt={'cpu_profile':args.cpu_profile,'native_cache':cache_identity,'cpu_baseline_release_qualified':False,'qualification_scope':'build and named unit controls only','archive':str(archive),'bytes':len(data),'sha256':sha(data),'binary_bytes':binary.stat().st_size,'binary_sha256':sha(binary.read_bytes()),
 'manifest_sha256':sha((runtime/'MANIFEST.json').read_bytes()),'skrillex_commit':COMMIT,'skrillex_tree':TREE,'exoboot_commit':xmanifest['commit'],
 'exoboot_tree':xmanifest['tree'],'native_source_archive_sha256':native_digest,'native_source_mode':native_source_mode,'physical_execution':False,
 **({'fixed_cache_diagnostics_version':fixed_diagnostics.VERSION} if args.fixed_cache_diagnostics else {})}
if args.with_installed1280:receipt['with_installed1280']=True
if args.with_installed1216:receipt['with_installed1216']=True
if args.with_gpu_submits:receipt['with_gpu_submits']=True
save('bundle-receipt.json',receipt)
if args.with_gpu_submits:
 fixed_diagnostics.audit_submit_binding(O,diagnostics,diagnostics['audit'],package=True)
print(json.dumps(receipt),flush=True)
