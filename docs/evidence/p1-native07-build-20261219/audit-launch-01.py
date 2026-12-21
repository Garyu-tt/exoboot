from pathlib import Path
import subprocess,sys,os
B=Path(__file__).parent
os.setpriority(os.PRIO_PROCESS,0,19)
with (B/'audit-01.stdout').open('xb') as out,(B/'audit-01.stderr').open('xb') as err:
 try: rc=subprocess.run([sys.executable,'-B',str(B/'audit-01.py')],cwd=B,stdout=out,stderr=err,timeout=120).returncode
 except subprocess.TimeoutExpired: rc=124
with (B/'audit-01.exit').open('x') as f:f.write(str(rc)+'\n');f.flush();os.fsync(f.fileno())
raise SystemExit(rc)
