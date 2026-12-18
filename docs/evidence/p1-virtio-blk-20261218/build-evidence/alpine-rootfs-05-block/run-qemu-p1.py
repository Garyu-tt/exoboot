#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib,resource
base=pathlib.Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492')
run=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-rootfs-05-block/qemu-p1')
run.mkdir()
runtime=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime')
compat=runtime.parent/'compat'
kernel=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/kernel-01/build/arch/x86/boot/bzImage')
image=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-rootfs-05-block/initramfs-p1-alpine-3.25.1-x86_64.cpio.gz')
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59'
assert sha(image)=='52e334f772f384a4e24788145b75d37636f248da0d7cc761cbaec48f999c84bd'
qemu=runtime/'usr/bin/qemu-system-x86_64'
env=os.environ.copy();env['LD_LIBRARY_PATH']=str(runtime/'usr/lib/x86_64-linux-gnu')+':'+str(compat)
cmd=['/usr/bin/timeout','-s','TERM','-k','5','60',str(qemu),'-L',str(runtime/'usr/share/qemu'),'-bios',str(runtime/'usr/share/seabios/bios-256k.bin'),'-machine','pc,accel=tcg','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-serial','file:'+str(run/'serial.log'),'-monitor','none','-net','none','-no-reboot']
record={'schema':'p1-qemu-kernel-userspace-v1','backend':'QEMU TCG software emulation','purpose':'negative missing-disk guard and devtmpfs check; no block I/O qualification','intentionally_no_disk':True,'skrillex_execution':False,'physical_execution':False,'guest_network':False,'command':cmd,'qemu_sha256':sha(qemu),'kernel_sha256':sha(kernel),'initrd_sha256':sha(image),'ld_library_path':env['LD_LIBRARY_PATH'],'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
(run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
t=time.monotonic()
with (run/'runner.log').open('xb') as f:
 p=subprocess.run(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env=env,timeout=70)
serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
markers=['P1BLK-FAIL:257a604bd141a8620188ca8c9b4e96f5 stage=missing-vda','P1:ALPINE block-exit=1','P1:ALPINE devtmpfs-mounted','P1:ALPINE release-exit=0','P1:ALPINE uname-exit=0','P1:ALPINE apk-version-exit=0','P1:ALPINE installed-packages-exit=0','P1:ALPINE local-userspace PASS','skrillex-alpine#']
record.update(exit_code=p.returncode,elapsed_seconds=round(time.monotonic()-t,3),markers={x:x in serial for x in markers},all_probe_markers=all(x in serial for x in markers),artifacts={n:{'bytes':(run/n).stat().st_size,'sha256':sha(run/n)} for n in ('serial.log','runner.log') if (run/n).exists()})
(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
