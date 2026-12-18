#!/usr/bin/env python3
import os,json,pathlib,subprocess,time,hashlib,shutil
base=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743')
run=base/'alpine-rootfs-05-block/qemu-p1-block-seabios'
run.mkdir()
runtime=pathlib.Path('/home/mirbi/projects/noosphere-novm-r02/runtime')
kernel=base/'kernel-01/build/arch/x86/boot/bzImage'
image=base/'alpine-rootfs-05-block/initramfs-p1-alpine-3.25.1-x86_64.cpio.gz'
original=base/'block-fixture-01/virtio-block.ext4'
disk=run/'virtio-block.ext4'
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(kernel)=='de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59'
assert sha(image)=='52e334f772f384a4e24788145b75d37636f248da0d7cc761cbaec48f999c84bd'
assert sha(original)=='aa09d16805e6f39f58965c0af3e2cb3020889d4eb0e27cbc72c20ae1fd30d44c'
shutil.copyfile(original,disk)
assert sha(disk)==sha(original)
qemu=runtime/'usr/bin/qemu-system-x86_64'
firmware=runtime/'usr/share/seabios/bios-256k.bin'
env=dict(os.environ);env['LD_LIBRARY_PATH']=str(runtime/'usr/lib/x86_64-linux-gnu')+':'+str(runtime.parent/'compat')
cmd=['/usr/bin/timeout','-s','TERM','-k','5','60',str(qemu),'-L',str(runtime/'usr/share/qemu'),'-bios',str(firmware),'-machine','microvm,accel=tcg,x-option-roms=off,pit=on,pic=on,rtc=on,isa-serial=on,acpi=off','-cpu','qemu64','-smp','1','-m','1536','-kernel',str(kernel),'-initrd',str(image),'-append','console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable','-nodefaults','-display','none','-serial','file:'+str(run/'serial.log'),'-monitor','none','-net','none','-no-reboot','-drive','id=p1disk,file='+str(disk)+',format=raw,if=none','-device','virtio-blk-device,drive=p1disk']
nonce='257a604bd141a8620188ca8c9b4e96f5'
record={'schema':'p1-qemu-block-control-v1','backend':'QEMU TCG software emulation','purpose':'Independent complete ext4 block script control using QEMU VirtIO MMIO; no Skrillex or physical acceptance','skrillex_execution':False,'physical_execution':False,'guest_network':False,'guest_input_commands_sent':[],'command':cmd,'qemu_sha256':sha(qemu),'firmware_sha256':sha(firmware),'kernel_sha256':sha(kernel),'initrd_sha256':sha(image),'original_disk_sha256':sha(original),'disk_before_sha256':sha(disk),'nonce':nonce,'ld_library_path':env['LD_LIBRARY_PATH'],'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
(run/'started.json').write_text(json.dumps(record,indent=2)+'\n')
t=time.monotonic()
with (run/'runner.log').open('xb') as f:
 p=subprocess.run(cmd,stdin=subprocess.DEVNULL,stdout=f,stderr=subprocess.STDOUT,env=env,timeout=70)
record.update(exit_code=p.returncode,elapsed_seconds=round(time.monotonic()-t,3))
serial=(run/'serial.log').read_text(errors='replace') if (run/'serial.log').exists() else ''
markers=['P1:ALPINE devtmpfs-mounted','P1BLK-BEGIN:'+nonce,'P1BLK-INPUT:'+nonce+' value=197','P1BLK-READBACK:'+nonce+'\n610\n','P1BLK-END:'+nonce,'P1:ALPINE block-exit=0','P1:ALPINE local-userspace PASS','skrillex-alpine#']
record['markers']={x:x in serial for x in markers}
positions=[serial.find(x) for x in markers]
record['all_markers_ordered']=all(x>=0 for x in positions) and positions==sorted(positions)
record['disk_after_sha256']=sha(disk)
record['original_disk_after_sha256']=sha(original)
post={}
for name,args in [('fsck-after',['/usr/sbin/e2fsck','-f','-n',str(disk)]),('read-after',['/usr/sbin/debugfs','-R','cat /result-'+nonce+'.txt',str(disk)])]:
 p=subprocess.run(args,capture_output=True,timeout=30)
 (run/(name+'.stdout')).write_bytes(p.stdout);(run/(name+'.stderr')).write_bytes(p.stderr)
 post[name]={'command':args,'tool_sha256':sha(pathlib.Path(args[0])),'exit_code':p.returncode,'stdout_sha256':hashlib.sha256(p.stdout).hexdigest()}
 if name=='read-after':post[name]['matches_expected_610']=p.stdout==b'610\n'
record['post_guest_read_only_checks']=post
record['control_pass']=record['all_markers_ordered'] and post['fsck-after']['exit_code']==0 and post['read-after']['matches_expected_610'] and sha(original)==record['original_disk_sha256']
record['artifacts']={p.name:{'bytes':p.stat().st_size,'sha256':sha(p)} for p in run.iterdir() if p.is_file()}
(run/'result.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
