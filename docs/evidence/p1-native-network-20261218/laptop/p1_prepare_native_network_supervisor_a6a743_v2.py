from pathlib import Path
import subprocess,sys,json,time
B=Path(__file__).resolve().parent
D=B/'p1-native-network-tools-a6a743-v2-supervisor'
if len(sys.argv)==1:
 D.mkdir(exist_ok=False)
 with (D/'supervisor.stdout').open('xb') as o,(D/'supervisor.stderr').open('xb') as e:
  p=subprocess.Popen([sys.executable,__file__,'worker'],stdin=subprocess.DEVNULL,stdout=o,stderr=e,creationflags=subprocess.CREATE_NO_WINDOW)
 (D/'pid').write_text(str(p.pid)+'\n')
 print(json.dumps({'supervisor_pid':p.pid}))
else:
 a=['wsl.exe','-d','Ubuntu','--','python3','/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1_prepare_native_network_a6a743_v2.py']
 (D/'argv.json').write_text(json.dumps(a,indent=2)+'\n')
 t=time.monotonic()
 with (D/'stdout').open('xb') as o,(D/'stderr').open('xb') as e:
  p=subprocess.run(a,stdout=o,stderr=e,timeout=450)
 (D/'result.json').write_text(json.dumps({'exit_code':p.returncode,'elapsed_seconds':time.monotonic()-t})+'\n')
