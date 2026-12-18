#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib,resource
base=pathlib.Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492')
run=base/'p1-userspace-a6a743-r2/qemu-p1'
run.mkdir()
runtime=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime')
compat=runtime.parent/'compat'
kernel=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/kernel-01/build/arch/x86/boot/bzImage')
image=base/'p1-userspace-a6a743-r2/initramfs/initramfs-p1-userspace.cpio.gz'
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59'
assert sha(image)=='c508233d6ca2400c98e4a61b8cae39463b35d4a9a6b1ff3ae8e39ea99c517940'
qemu=runtime/'usr/bin/qemu-system-x86_64'
env=os.environ.copy();env['LD_LIBRARY_PATH']=str(runtime/'usr/lib/x86_64-linux-gnu')+':'+str(compat)
cmd=['/usr/bin/timeout','-s','TERM','-k','5','60',str(qemu),'-L',str(runtime/'usr/share/qemu'),'-bios',str(runtime/'usr/share/seabios/bios-256k.bin'),'-machine','pc,accel=tcg','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-serial','file:'+str(run/'serial.log'),'-monitor','none','-net','none','-no-reboot']
record={'schema':'p1-qemu-kernel-userspace-v1','backend':'QEMU TCG software emulation','skrillex_execution':False,'physical_execution':False,'guest_network':False,'command':cmd,'qemu_sha256':sha(qemu),'kernel_sha256':sha(kernel),'initrd_sha256':sha(image),'ld_library_path':env['LD_LIBRARY_PATH'],'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
(run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
t=time.monotonic()
with (run/'runner.log').open('xb') as f:
 p=subprocess.run(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env=env,timeout=70)
serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
markers=['P1:dynamic-enter','P1:file-io PASS','P1:mmap-mprotect PASS','P1:fork-exec-wait PASS child_exit=37 child_value=526','P1:pthread-tls PASS workers=2 tls=71,23,41 values=76,130','P1:futex-wait-wake PASS awakened=1 returned=43','P1:SUITE PASS','P1:init probe-exit=0','skrillex-p1#']
record.update(exit_code=p.returncode,elapsed_seconds=round(time.monotonic()-t,3),markers={x:x in serial for x in markers},all_probe_markers=all(x in serial for x in markers),artifacts={n:{'bytes':(run/n).stat().st_size,'sha256':sha(run/n)} for n in ('serial.log','runner.log') if (run/n).exists()})
(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
