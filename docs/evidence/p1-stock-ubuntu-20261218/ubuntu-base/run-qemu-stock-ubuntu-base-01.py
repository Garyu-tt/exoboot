#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib
base=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743')
run=base/'ubuntu-rootfs-01/qemu-stock-ubuntu-base-01';run.mkdir()
runtime=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime')
kernel=base/'stock-ubuntu-6.8.0-151/package-root/boot/vmlinuz-6.8.0-151-generic'
image=base/'ubuntu-rootfs-01/initramfs-p1-ubuntu-24.04.5-amd64.cpio.gz'
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be'
assert sha(image)=='75cc323c39add7aa499b00fcb58dcbb0beb2b8169385b6d3a1da393654a2cac3'
qemu=runtime/'usr/bin/qemu-system-x86_64'
firmware=runtime/'usr/share/seabios/bios-microvm.bin'
env=dict(os.environ,LD_LIBRARY_PATH=str(runtime/'usr/lib/x86_64-linux-gnu')+':'+str(runtime.parent/'compat'))
cmd=['/usr/bin/timeout','-s','TERM','-k','5','180',str(qemu),'-L',str(runtime/'usr/share/qemu'),'-bios',str(firmware),'-machine','microvm,accel=tcg,x-option-roms=on,pit=on,pic=on,rtc=on,isa-serial=on,acpi=off','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-serial','file:'+str(run/'serial.log'),'-monitor','none','-no-reboot','-rtc','base=utc,clock=host','-net','none']
nonce=None
record={'schema':'p1-qemu-original-ubuntu-base-control-v1','backend':'QEMU TCG software emulation','purpose':'Independent original Ubuntu kernel with matching original Ubuntu Base; diagnostic init, no systemd or KDE','skrillex_execution':False,'physical_execution':False,'stock_os_acceptance':False,'guest_input_commands_sent':[],'command':cmd,'qemu_sha256':sha(qemu),'firmware_sha256':sha(firmware),'kernel_sha256':sha(kernel),'initrd_sha256':sha(image),'nonce':nonce,'ld_library_path':env['LD_LIBRARY_PATH'],'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
t=time.monotonic();stopped=False
with (run/'runner.log').open('xb') as f:
 p=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env=env)
 record['timeout_pid']=p.pid;record['proc_starttime']=pathlib.Path(f'/proc/{p.pid}/stat').read_text().split()[21]
 (run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
 while p.poll() is None:
  serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
  if 'P1:UBUNTU local-userspace ' in serial and 'skrillex-ubuntu#' in serial:
   p.terminate();stopped=True;break
  time.sleep(1)
 rc=p.wait(timeout=10)
serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
markers=['P1:UBUNTU release-exit=0','P1:UBUNTU architecture-exit=0','P1:UBUNTU libc-exit=0','P1:UBUNTU apt-version-exit=0','P1:UBUNTU package-versions-exit=0','P1:UBUNTU local-userspace PASS','skrillex-ubuntu#']
positions=[serial.find(x) for x in markers]
record.update(exit_code=rc,elapsed_seconds=round(time.monotonic()-t,6),completion_triggered_stop=stopped,markers={x:x in serial for x in markers},all_markers_ordered=all(x>=0 for x in positions) and positions==sorted(positions),end_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()))
record['control_pass']=record['all_markers_ordered']
record['artifacts']={p.name:{'bytes':p.stat().st_size,'sha256':sha(p)} for p in run.iterdir() if p.is_file()}
(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True)
