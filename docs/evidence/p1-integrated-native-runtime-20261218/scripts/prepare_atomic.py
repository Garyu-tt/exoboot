from pathlib import Path
import urllib.request,hashlib,subprocess,json
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
P=B/'p1-integrated-atomic-20261218-v1';P.mkdir(exist_ok=False)
url='https://deb.debian.org/debian/pool/main/g/gcc-14/libatomic1_14.2.0-19_arm64.deb'
b=urllib.request.urlopen(url,timeout=60).read();digest=hashlib.sha256(b).hexdigest()
assert digest=='7ccff90234484bf21ae5ecb79d25b6a84b2f4038f65dd139085b2e3a937cd8dc'
pkg=P/'libatomic1_14.2.0-19_arm64.deb';pkg.write_bytes(b)
r=P/'root';r.mkdir();subprocess.run(['dpkg-deb','-x',str(pkg),str(r)],check=True)
p=r/'usr/lib/aarch64-linux-gnu/libatomic.so.1';real=p.resolve();assert real.is_file()
metadata=subprocess.check_output(['dpkg-deb','-f',str(pkg)]);(P/'metadata.txt').write_bytes(metadata)
elf=subprocess.check_output(['aarch64-linux-gnu-readelf','-h','-d',str(real)]);(P/'elf.txt').write_bytes(elf)
m={'package':str(pkg),'url':url,'package_sha256':digest,'package_bytes':len(b),'library':{'path':str(real),'soname':'libatomic.so.1','bytes':real.stat().st_size,'sha256':hashlib.sha256(real.read_bytes()).hexdigest()},'copyright_is_file':(r/'usr/share/doc/libatomic1/copyright').is_file()}
(P/'receipt.json').write_text(json.dumps(m,indent=2)+'\n');print(json.dumps(m))
