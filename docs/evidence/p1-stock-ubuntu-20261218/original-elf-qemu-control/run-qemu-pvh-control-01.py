#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib,signal
P=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743');D=P/'stock-elf64-loader-01';run=D/'qemu-pvh-control-01';run.mkdir();R=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime');kernel=D/'vmlinux.original.elf';image=P/'alpine-rootfs-03/initramfs-p1-alpine-3.25.1-x86_64.cpio.gz';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390';assert sha(image)=='fed56e62acb742b060c80f5347e5c50e6cde0516bc6b104e7f9932787d0032b2'
qemu=R/'usr/bin/qemu-system-x86_64';env=dict(os.environ);env['LD_LIBRARY_PATH']=str(R/'usr/lib/x86_64-linux-gnu')+':'+str(R.parent/'compat')
cmd=[str(qemu),'-L',str(R/'usr/share/qemu'),'-bios',str(R/'usr/share/seabios/bios-256k.bin'),'-machine','pc,accel=tcg','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-serial','file:'+str(run/'serial.log'),'-monitor','none','-net','none','-no-reboot'];markers=['P1:ALPINE release-exit=0','P1:ALPINE uname-exit=0','P1:ALPINE apk-version-exit=0','P1:ALPINE installed-packages-exit=0','P1:ALPINE local-userspace PASS','skrillex-alpine#'];record={'purpose':'Independent original ELF64 control through QEMU standard PVH entry; this is not the Skrillex direct64 entry path','physical_execution':False,'skrillex_execution':False,'stock_full_os_acceptance':False,'guest_commands_sent':[],'kernel_elf_sha256':sha(kernel),'initrd_sha256':sha(image),'qemu_sha256':sha(qemu),'command':cmd,'ld_library_path':env['LD_LIBRARY_PATH'],'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'wall_bound_seconds':120}
t=time.monotonic();completed=False
with (run/'runner.log').open('xb') as f:
 p=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env=env);record['pid']=p.pid;record['proc_starttime']=pathlib.Path('/proc/'+str(p.pid)+'/stat').read_text().split()[21];(run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
 while p.poll() is None and time.monotonic()-t<120:
  b=(run/'serial.log').read_bytes() if (run/'serial.log').exists() else b''
  if all(x.encode() in b for x in markers):completed=True;break
  time.sleep(0.25)
 if p.poll() is None:
  p.terminate()
  try:p.wait(5)
  except subprocess.TimeoutExpired:p.kill();p.wait()
record.update(exit_code=p.returncode,elapsed_seconds=round(time.monotonic()-t,6),completion_triggered_stop=completed,markers={x:x.encode() in (run/'serial.log').read_bytes() for x in markers} if (run/'serial.log').exists() else {},artifacts={n:{'bytes':(run/n).stat().st_size,'sha256':sha(run/n)} for n in ['serial.log','runner.log'] if (run/n).exists()});(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record))
