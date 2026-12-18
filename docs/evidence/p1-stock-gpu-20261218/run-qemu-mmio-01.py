#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib
base=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743')
work=base/'stock-gpu-probe-01'
run=work/'qemu-mmio-01';run.mkdir()
runtime=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime')
kernel=base/'stock-ubuntu-6.8.0-151/package-root/boot/vmlinuz-6.8.0-151-generic'
image=work/'image/initramfs-p1-stock-gpu-6.8.0-151.cpio.gz'
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be'
assert sha(image)=='59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550'
qemu=runtime/'usr/bin/qemu-system-x86_64'
firmware=runtime/'usr/share/seabios/bios-microvm.bin'
modules=runtime/'usr/lib/x86_64-linux-gnu/qemu'
env=dict(os.environ,LD_LIBRARY_PATH=str(runtime/'usr/lib/x86_64-linux-gnu')+':'+str(runtime.parent/'compat'),QEMU_MODULE_DIR=str(modules))
device='virtio-gpu-device,edid=off,event_idx=off,indirect_desc=off,packed=off,queue_reset=off,any_layout=off,notify_on_empty=off,max_outputs=1,xres=720,yres=1280'
cmd=['/usr/bin/timeout','-s','TERM','-k','5','180',str(qemu),'-L',str(runtime/'usr/share/qemu'),'-bios',str(firmware),'-machine','microvm,accel=tcg,x-option-roms=on,pit=on,pic=on,rtc=on,isa-serial=on,acpi=off,auto-kernel-cmdline=on','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-global','virtio-mmio.force-legacy=false','-device',device,'-serial','file:'+str(run/'serial.log'),'-monitor','none','-no-reboot','-rtc','base=utc,clock=host','-net','none']
nonce='fefe3f0326dd25d039414c1ab922d3ee'
record={'schema':'p1-qemu-stock-gpu-mmio-driver-control-v1','backend':'QEMU TCG, standard modern VirtIO-MMIO, non-3D GPU','skrillex_execution':False,'physical_execution':False,'guest_3d_rendering':False,'presentation':False,'full_distribution_acceptance':False,'command':cmd,'qemu_sha256':sha(qemu),'firmware_sha256':sha(firmware),'qemu_gpu_module_sha256':sha(modules/'hw-display-virtio-gpu.so'),'kernel_sha256':sha(kernel),'initrd_sha256':sha(image),'nonce':nonce,'environment':{k:env[k] for k in ('LD_LIBRARY_PATH','QEMU_MODULE_DIR')},'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
start=time.monotonic();stopped=False
with (run/'runner.log').open('xb') as log:
 p=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,stdout=log,stderr=subprocess.STDOUT,env=env)
 record['timeout_pid']=p.pid;record['proc_starttime']=pathlib.Path(f'/proc/{p.pid}/stat').read_text().split()[21]
 (run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
 while p.poll() is None:
  serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
  if 'P1GPU-END:'+nonce in serial and 'skrillex-stock-gpu#' in serial:
   p.terminate();stopped=True;break
  time.sleep(0.5)
 rc=p.wait(timeout=10)
serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
markers=['P1GPU-BEGIN:'+nonce,'P1GPU-PROBE:'+nonce+' stage=module-hashes exit=0','P1GPU-PROBE:'+nonce+' stage=dma-buf-insmod exit=0','P1GPU-PROBE:'+nonce+' stage=gpu-insmod exit=0','P1GPU-OBSERVED:'+nonce+' bound=1 card=1','P1GPU-DRIVER-PASS:'+nonce,'P1GPU-END:'+nonce,'skrillex-stock-gpu#']
positions=[serial.find(x) for x in markers]
record.update(exit_code=rc,elapsed_seconds=round(time.monotonic()-start,6),completion_triggered_stop=stopped,markers={x:x in serial for x in markers},all_markers_ordered=all(x>=0 for x in positions) and positions==sorted(positions),end_utc=time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()))
record['control_pass']=record['all_markers_ordered'] and 'virtio_mmio.device=512@' in serial
record['artifacts']={p.name:{'bytes':p.stat().st_size,'sha256':sha(p)} for p in run.iterdir() if p.is_file()}
(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record),flush=True)
