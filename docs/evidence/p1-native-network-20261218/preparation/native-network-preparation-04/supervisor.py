from pathlib import Path
import subprocess,json,time,os,signal
p=Path(__file__).parent
a=['python3',str(p/'prepare-native-network-tools.py'),'--verification-root','/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-rootfs-01/rootfs','--keyring','/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-rootfs-01/rootfs/usr/share/keyrings/ubuntu-archive-keyring.gpg','--output',str(p/'prepared')]
(p/'argv.json').write_text(json.dumps(a,indent=2)+'\n')
t=time.monotonic()
with (p/'stdout').open('xb') as o,(p/'stderr').open('xb') as e:
 child=subprocess.Popen(a,stdout=o,stderr=e,start_new_session=True)
 timedout=False
 try: result=child.wait(timeout=600)
 except subprocess.TimeoutExpired:
  timedout=True;os.killpg(child.pid,signal.SIGTERM)
  try: result=child.wait(timeout=5)
  except subprocess.TimeoutExpired: os.killpg(child.pid,signal.SIGKILL);result=child.wait()
(p/'result.json').write_text(json.dumps({'exit_code':result,'timeout':timedout,'elapsed_seconds':time.monotonic()-t})+'\n')
