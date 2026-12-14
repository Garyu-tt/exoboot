#!/usr/bin/env python3
"""Standalone loopback MEAPI service, sharing the existing USB worker."""
import argparse
import queue
import threading
import signal
from pathlib import Path
from meapi_http import GatewayView,start_gateway,stop_gateway,PPM_HEADER,WIDTH,HEIGHT
from meapi_reconnect import SessionState
from meapi_kvm import worker,capture_loop
from meapi_kvm_pad import PadState
from meapi_kvm_power import PowerPanel

class Gateway:
    def __init__(self,port,vid=None,pid=None,key=None,demo=False,worker_fn=worker,runtime_profile=False,runtime_live=False,runtime_timed=False):
        self.port=port;self.vid=vid;self.pid=pid;self.key=key;self.demo=demo
        self.stop=threading.Event();self.commands=queue.Queue(8);self.frames=queue.Queue(1)
        self.pad=PadState();self.power=PowerPanel()
        self.view=GatewayView(demo=demo,headless=True,runtime_profile=runtime_profile,runtime_live=runtime_live,runtime_timed=runtime_timed)
        self.session=SessionState(self.commands,self.frames,self.pad,self.power,self.view)
        self.worker_fn=worker_fn;self.http=None;self.thread=None
    def notify(self,message):
        self.view.set_message(str(message))
    def _run(self):
        try:
            if self.demo:self._demo()
            else:self.worker_fn(self.vid,self.pid,self.key,self.stop,self.commands,self.frames,
                                self.notify,self.pad,self.power,self.session)
        except InterruptedError:
            if not self.stop.is_set():self.notify("Worker interrupted")
        except Exception as exc:
            self.notify("Worker stopped: "+str(exc))
        finally:
            self.session.reset();self.stop.set()
    def _demo(self):
        # Synthetic framebuffer and input sink only; never opens USB.
        service=self
        class DemoClient:
            def info(self):return 48,0,0,False
            def gamepad(self,*args):pass
            def click(self,x,y):pass
        base=bytes((32,48,64))*(WIDTH*HEIGHT)
        def grab(exchange,between,**kw):
            between()
            buttons,axes,_=service.pad.snapshot()
            color=(200 if buttons else 32,180 if axes[1]!=2048 else 48,64)
            rgb=bytes(color)*WIDTH*24+base[WIDTH*24*3:]
            return PPM_HEADER+rgb
        capture_loop(DemoClient(),self.stop,self.commands,self.frames,self.notify,
                     grab=grab,pad=self.pad,power=self.power,session=self.session,min_interval=.15)
    def start(self):
        if self.http is not None or self.thread is not None:raise RuntimeError("already started")
        self.http=start_gateway(self.port,self.view)
        try:
            self.thread=threading.Thread(target=self._run,name="MEAPI USB owner")
            self.thread.start()
        except BaseException:
            stop_gateway(*self.http);self.http=None;raise
        return self.http[0].authority
    def close(self):
        self.stop.set()
        if self.http is not None:
            stop_gateway(*self.http);self.http=None
        if self.thread is not None and self.thread.is_alive():self.thread.join()

def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--demo",action="store_true",help="synthetic local session, no hardware access")
    p.add_argument("--port",type=int,default=8765)
    p.add_argument("--runtime-profile",action="store_true",help="read terminal diagnostic receipt once per USB session")
    p.add_argument("--runtime-live",action="store_true",help="read retained post-job history once per USB session")
    p.add_argument("--runtime-timed",action="store_true",help="read terminal stage timing once per USB session")
    p.add_argument("--vid",type=lambda s:int(s,0))
    p.add_argument("--pid",type=lambda s:int(s,0))
    p.add_argument("--key",type=Path)
    a=p.parse_args(argv)
    if not 0<=a.port<=65535:p.error("invalid port")
    if a.demo:
        if any(x is not None for x in (a.vid,a.pid,a.key)):p.error("demo and USB options are exclusive")
        key=None
    else:
        if not a.vid or not a.pid or not 0<a.vid<65535 or not 0<a.pid<65535 or a.key is None:
            p.error("explicit VID, PID and provisioned key file required")
        try:key=a.key.read_bytes()
        except OSError:p.error("cannot read key file")
        if len(key)!=32:p.error("expected 32-byte key")
    app=Gateway(a.port,a.vid,a.pid,key,a.demo,runtime_profile=a.runtime_profile,runtime_live=a.runtime_live,runtime_timed=a.runtime_timed)
    requested_shutdown=False
    def shutdown(*_):
        nonlocal requested_shutdown
        requested_shutdown=True;app.stop.set()
    previous=signal.signal(signal.SIGTERM,shutdown)
    try:
        authority=app.start()
        print(f"{'Demo' if a.demo else 'MEAPI'} console: http://{authority}/",flush=True)
        # Exit cleanly after a terminal worker failure or operator shutdown.
        while app.http[1].is_alive():
            app.http[1].join(.25)
            if app.stop.is_set():break
    except KeyboardInterrupt:requested_shutdown=True
    finally:
        app.close();signal.signal(signal.SIGTERM,previous)
    if not requested_shutdown:
        import sys
        print("MEAPI stopped: "+app.view.status()["message"],file=sys.stderr,flush=True)
        return 1
    return 0

if __name__=="__main__":raise SystemExit(main())
