from pathlib import Path
import hashlib,json,os,shutil,subprocess,tarfile,urllib.request
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
P=B/'p1-integrated-deps-20261218-v2'
P.mkdir(exist_ok=False)
D=P/'downloads';D.mkdir()
R=P/'root';R.mkdir()
records=[]
def sha(b):return hashlib.sha256(b).hexdigest()
def run(name,args,cwd=None,env=None):
 r=subprocess.run([str(x) for x in args],cwd=cwd,env=env,capture_output=True,timeout=180)
 (P/(name+'.stdout')).write_bytes(r.stdout);(P/(name+'.stderr')).write_bytes(r.stderr)
 records.append({'name':name,'argv':[str(x) for x in args],'exit_code':r.returncode,'stdout_sha256':sha(r.stdout),'stderr_sha256':sha(r.stderr)})
 (P/'commands.json').write_text(json.dumps(records,indent=2)+'\n')
 print(json.dumps({'name':name,'exit_code':r.returncode}),flush=True)
 if r.returncode:raise RuntimeError(name+': '+r.stderr[-1000:].decode(errors='replace'))
packages=[
 ('pool/main/libs/libslirp/libslirp0_4.8.0-1+deb13u1_arm64.deb','e02a43a6d199ff9163da97e5037c132701514144130ca0ac1aaa19254ab1ce3d'),
 ('pool/main/libs/libslirp/libslirp-dev_4.8.0-1+deb13u1_arm64.deb','4ab0fbb7afc99ee7df4aae93f0efe40639b19bf9ebb9c77c27b1a29a32feeaae'),
 ('pool/main/g/glib2.0/libglib2.0-0t64_2.84.4-3~deb13u5_arm64.deb','d446f0ea85fb9dc411219ce861e59e5eabe1981c796918771a7d2aa97cc72481'),
 ('pool/main/p/pcre2/libpcre2-8-0_10.46-1~deb13u3_arm64.deb','1a02b7129990690ea095fd35d7ace6853742923d158019e1fb4ef27efd2c51a7')]
inputs=[]
for relative,digest in packages:
 url='https://deb.debian.org/debian/'+relative
 cached=B/'p1-integrated-deps-20261218-v1/downloads'/Path(relative).name
 data=cached.read_bytes() if cached.is_file() else urllib.request.urlopen(url,timeout=60).read(16*1024*1024)
 if sha(data)!=digest:raise ValueError('package checksum '+relative)
 package=D/Path(relative).name;package.write_bytes(data)
 inputs.append({'url':url,'bytes':len(data),'sha256':digest,'verification':'SHA256 published by packages.debian.org; no package installation'})
 run('extract-'+package.stem,['dpkg-deb','-x',package,R])
 # Record the package's original metadata rather than claiming only guessed deps.
 run('metadata-'+package.stem,['dpkg-deb','-f',package])
url='https://www.freedesktop.org/software/libevdev/libevdev-1.13.7.tar.xz'
digest='0caf824971108f15bb2ad356433bae198d7d3bf1e82d43f63626e069e060bfa6'
cached=B/'p1-input-native-a6a743-v1/libevdev-1.13.7.tar.xz'
data=cached.read_bytes() if cached.is_file() else urllib.request.urlopen(url,timeout=60).read(2*1024*1024)
if sha(data)!=digest:raise ValueError('libevdev source checksum')
archive=D/'libevdev-1.13.7.tar.xz';archive.write_bytes(data)
inputs.append({'url':url,'bytes':len(data),'sha256':digest})
S=P/'source';S.mkdir()
with tarfile.open(archive) as t:
 for m in t:
  if m.name.startswith('/') or '..' in Path(m.name).parts:raise ValueError('unsafe source path')
 t.extractall(S,filter='data')
L=S/'libevdev-1.13.7'
cc=Path('/usr/bin/aarch64-linux-gnu-gcc')
if sha(cc.read_bytes())!='50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603':raise ValueError('compiler mismatch')
env=os.environ.copy();env.update(CC=str(cc),CFLAGS='-O2 -mcpu=cortex-a57 -mno-outline-atomics',PKG_CONFIG_LIBDIR=str(P/'empty-pkgconfig'))
run('libevdev-configure',['./configure','--host=aarch64-linux-gnu','--disable-shared','--enable-static','--disable-dependency-tracking'],L,env)
run('libevdev-build',['make','-C','libevdev','-j2'],L,env)
net=P/'net-lib';net.mkdir()
libroot=R/'usr/lib/aarch64-linux-gnu'
files=[]
for pattern in ['libslirp.so.0.*','libglib-2.0.so.0.*','libpcre2-8.so.0.*']:
 matches=[p for p in libroot.glob(pattern) if not p.is_symlink()]
 if len(matches)!=1:raise ValueError('ambiguous net library '+pattern)
 original=matches[0];target=net/original.name;shutil.copyfile(original,target)
 soname=pattern.split('.*')[0];(net/soname).symlink_to(target.name)
 files.append({'path':str(target),'bytes':target.stat().st_size,'sha256':sha(target.read_bytes()),'soname':soname})
 run('elf-'+soname,['aarch64-linux-gnu-readelf','-h','-d',target])
lib=L/'libevdev/.libs/libevdev.a'
receipt={'schema':'p1-integrated-native-dependencies-v1','inputs':inputs,'commands':records,'net_libraries':files,
 'libevdev':{'root':str(L),'archive':str(lib),'bytes':lib.stat().st_size,'sha256':sha(lib.read_bytes())},
 'slirp_headers':str(R/'usr/include/slirp'),'net_library_directory':str(net),'no_system_install':True,'physical_execution':False}
(P/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps({'ready':True,'receipt':str(P/'receipt.json'),'libevdev':receipt['libevdev'],'net_libraries':files}),flush=True)
