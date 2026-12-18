#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib,resource
base=pathlib.Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492')
run=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/stock-ubuntu-6.8.0-151/qemu-stock-01')
run.mkdir()
runtime=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime')
compat=runtime.parent/'compat'
kernel=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/stock-ubuntu-6.8.0-151/package-root/boot/vmlinuz-6.8.0-151-generic')
image=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-rootfs-03/initramfs-p1-alpine-3.25.1-x86_64.cpio.gz')
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be'
assert sha(image)=='fed56e62acb742b060c80f5347e5c50e6cde0516bc6b104e7f9932787d0032b2'
qemu=runtime/'usr/bin/qemu-system-x86_64'
env=os.environ.copy();env['LD_LIBRARY_PATH']=str(runtime/'usr/lib/x86_64-linux-gnu')+':'+str(compat)
cmd=['/usr/bin/timeout','-s','TERM','-k','5','90',str(qemu),'-L',str(runtime/'usr/share/qemu'),'-bios',str(runtime/'usr/share/seabios/bios-256k.bin'),'-machine','pc,accel=tcg','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-serial','file:'+str(run/'serial.log'),'-monitor','none','-net','none','-no-reboot']
record={'schema':'p1-qemu-stock-kernel-diagnostic-v1','kernel_source':'unchanged official Ubuntu 24.04 LTS package 6.8.0-151.151','stock_full_os_acceptance':False,'qualification':'Original Ubuntu kernel with existing Alpine diagnostic initrd solely to localize CPU/platform bootstrap; not a matching Ubuntu system acceptance','backend':'QEMU TCG software emulation','skrillex_execution':False,'physical_execution':False,'guest_network':False,'command':cmd,'qemu_sha256':sha(qemu),'kernel_sha256':sha(kernel),'initrd_sha256':sha(image),'ld_library_path':env['LD_LIBRARY_PATH'],'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
(run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
t=time.monotonic()
with (run/'runner.log').open('xb') as f:
 p=subprocess.run(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env=env,timeout=100)
serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
markers=['P1:ALPINE release-exit=0','P1:ALPINE uname-exit=0','P1:ALPINE apk-version-exit=0','P1:ALPINE installed-packages-exit=0','P1:ALPINE local-userspace PASS','skrillex-alpine#']
record.update(exit_code=p.returncode,elapsed_seconds=round(time.monotonic()-t,3),markers={x:x in serial for x in markers},all_probe_markers=all(x in serial for x in markers),artifacts={n:{'bytes':(run/n).stat().st_size,'sha256':sha(run/n)} for n in ('serial.log','runner.log') if (run/n).exists()})
(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
