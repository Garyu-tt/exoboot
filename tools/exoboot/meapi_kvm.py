#!/usr/bin/env python3
"""Cable-local KVM viewer: one USB owner, authenticated pointer, sequential snapshots."""
import argparse
import queue
import secrets
import threading
import time
from pathlib import Path
from meapi_admin import Client
from meapi_screen import download,reply,WIDTH,HEIGHT
from meapi_usb import SLOT
from meapi_delta import Delta
from usb_snapshot import select_interface

def latest(q,item):
    try:q.put_nowait(item)
    except queue.Full:
        try:q.get_nowait()
        except queue.Empty:pass
        q.put_nowait(item)

def map_point(x,y,w,h):
    if w<=0 or h<=0 or not 0<=x<w or not 0<=y<h:return None
    return min(WIDTH-1,x*WIDTH//w),min(HEIGHT-1,y*HEIGHT//h)

def capture_loop(client,stop,commands,frames,notify,clock=time.monotonic,
                 grab=download,min_interval=0.10):
    rev,_,_,_=client.info()
    if rev>=46 and grab is download:grab=Delta(compressed=rev>=47).grab
    notify(f"MEAPI R{rev}; {'compressed delta' if rev>=47 else 'delta' if rev>=46 else 'LZ4' if rev>=38 else 'raw'} snapshots")
    def between():
        if stop.is_set():raise InterruptedError("viewer closed")
        # Bounded queue; process at most one click between video chunks.
        try:x,y=commands.get_nowait()
        except queue.Empty:return
        client.click(x,y)
    while not stop.is_set():
        start=clock()
        wire=[0]
        frame=grab(lambda p:client.request(p,auth=False),compressed=rev>=38,
                   report=lambda n:wire.__setitem__(0,n),between=between)
        elapsed=max(clock()-start,0.000001)
        latest(frames,(frame,wire[0],elapsed))
        between()
        stop.wait(max(0,min_interval-elapsed))

def worker(vid,pid,key,stop,commands,frames,notify):
    dev=intf=None;claimed=False
    try:
        import usb.core,usb.util
        try:
            import libusb_package
            backend=libusb_package.get_libusb1_backend()
        except ImportError:backend=None
        devices=list(usb.core.find(find_all=True,idVendor=vid,idProduct=pid,backend=backend))
        if len(devices)!=1:raise RuntimeError("expected exactly one selected device")
        dev=devices[0];intf=select_interface(dev.get_active_configuration())
        usb.util.claim_interface(dev,intf.bInterfaceNumber);claimed=True
        gen=secrets.randbelow(0xffffffff)+1
        def exchange(raw,seq):
            if dev.write(1,raw,timeout=5000)!=SLOT:raise IOError("short USB write")
            return reply(bytes(dev.read(0x81,SLOT,timeout=15000)),gen,seq)
        client=Client(exchange,key,gen);client.open()
        capture_loop(client,stop,commands,frames,notify)
    except InterruptedError:pass
    except Exception as e:notify(f"Disconnected: {e}. No automatic command replay.")
    finally:
        if claimed:
            try:usb.util.release_interface(dev,intf.bInterfaceNumber)
            finally:usb.util.dispose_resources(dev)
        stop.set()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid",required=True,type=lambda s:int(s,0))
    p.add_argument("--pid",required=True,type=lambda s:int(s,0))
    p.add_argument("--key",required=True,type=Path)
    a=p.parse_args()
    if not 0<a.vid<65535 or not 0<a.pid<65535:p.error("invalid USB identity")
    key=a.key.read_bytes()
    if len(key)!=32:p.error("expected 32-byte key")
    import tkinter as tk
    root=tk.Tk();root.title("Exoboot MEAPI KVM")
    label=tk.Label(root,text="Connecting...",width=100);label.pack()
    canvas=tk.Canvas(root,width=WIDTH//2,height=HEIGHT//2,bg="black",highlightthickness=0)
    canvas.pack()
    image_id=canvas.create_image(0,0,anchor="nw")
    stop=threading.Event();commands=queue.Queue(8);frames=queue.Queue(1);messages=queue.Queue(1)
    notify=lambda s:latest(messages,s)
    ready=False;photo=None
    def click(e):
        if not ready or stop.is_set():return
        pt=map_point(e.x,e.y,WIDTH//2,HEIGHT//2)
        if pt:
            try:commands.put_nowait(pt)
            except queue.Full:label.configure(text="Input queue full; click discarded")
    canvas.bind("<Button-1>",click)
    def poll():
        nonlocal ready,photo
        try:
            frame,n,dt=frames.get_nowait()
            photo=tk.PhotoImage(data=frame,format="PPM").subsample(2,2)
            canvas.itemconfigure(image_id,image=photo);ready=True
            label.configure(text=f"Frame {dt:.2f}s | {n:,} wire bytes | {1/dt:.2f} capture FPS")
        except queue.Empty:pass
        try:label.configure(text=messages.get_nowait())
        except queue.Empty:pass
        if stop.is_set():ready=False
        root.after(30,poll)
    t=threading.Thread(target=worker,args=(a.vid,a.pid,key,stop,commands,frames,notify))
    def close():stop.set();root.destroy()
    root.protocol("WM_DELETE_WINDOW",close)
    t.start();root.after(30,poll)
    try:root.mainloop()
    finally:stop.set();t.join()

if __name__=="__main__":main()
