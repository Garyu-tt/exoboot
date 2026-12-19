from pathlib import Path
import os,sys
base=Path(__file__).parent
fd=os.open(base/'driver-console.log',os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
os.dup2(fd,1);os.dup2(fd,2);os.close(fd)
os.execv(sys.executable,[sys.executable,'-u',str(base/'build_driver.py')])
