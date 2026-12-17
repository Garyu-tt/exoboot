#!/usr/bin/env python3
"""Cable-local KVM viewer: one USB owner, authenticated pointer, sequential snapshots."""
import argparse
import queue
import secrets
import threading
import time
from pathlib import Path
from meapi_admin import Client,CommandRejected
from meapi_screen import download,reply,WIDTH,HEIGHT
from meapi_usb import SLOT
from meapi_delta import Delta
from meapi_kvm_pad import PadState,PadService
from meapi_kvm_power import PowerPanel,service_power,ACTIONS
from meapi_reconnect import SessionState,DevicePin,ReconnectRequested,run_reconnect
from meapi_interface import InterfaceUnavailable, OPCODE as INTERFACE_OPCODE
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
                 grab=download,min_interval=0.10,pad=None,power=None,session=None):
    rev,_,_,allowed=client.info()
    if power is not None:power.connected(allowed)
    if session is not None:session.connected(browser_input=pad is not None and rev>=45)
    interface=getattr(session,"interface",None)
    if interface is not None and hasattr(client,"interface_exchange"):
        epoch,_,_=session.snapshot()
        try:interface.attach(client,epoch)
        except InterfaceUnavailable:
            # Optional new firmware extension. Existing KVM stays usable when
            # this authenticated capability is absent or not understood.
            pass
        view=getattr(session,"view",None)
        if view is not None:view.interface_changed(epoch)
    checked=clock() if power is not None else 0
    batch=None
    # The existing USB owner alone samples the registry; HTTP never touches USB.
    telemetry_view=getattr(session,'view',None)
    telemetry_read=getattr(client,'telemetry_snapshot',None)
    telemetry_due=clock()
    pad_service=PadService(pad) if pad is not None and rev>=45 else None
    if pad is not None:pad.enable(pad_service is not None)
    if rev>=46 and grab is download:
        grab=Delta(compressed=rev>=47).grab
        if rev>=48:batch=client.read_batch
    notify(f"MEAPI R{rev}; {'compressed delta' if rev>=47 else 'delta' if rev>=46 else 'LZ4' if rev>=38 else 'raw'} snapshots")
    def between():
        nonlocal checked
        if stop.is_set():
            if pad_service:pad_service.release(client)
            raise InterruptedError("viewer closed")
        if power is not None:
            def release():
                if pad_service:pad_service.release(client)
                while True:
                    try:commands.get_nowait()
                    except queue.Empty:break
            if service_power(power,client,stop,release,clock):
                if session is not None:raise ReconnectRequested("power ACK")
                stop.set();raise InterruptedError("power ACK")
            now=clock()
            if now-checked>=2 and power.status()[0] in ("ready","blocked"):
                power.connected(client.info()[3]);checked=now
        if session:session.expire_browser()
        if pad_service:pad_service.tick(client,clock())
        if interface is not None:
            epoch,online,_=session.snapshot()
            if online:interface.service_one(client,epoch)
        # Bounded queue; process at most one click between video chunks.
        try:x,y=commands.get_nowait()
        except queue.Empty:return
        client.click(x,y)
    while not stop.is_set():
        start=clock()
        if power is not None:between()
        elif pad_service:
            if session:session.expire_browser()
            pad_service.tick(client,start)
        wire=[0]
        frame=grab(lambda p:client.request(p,auth=False),compressed=rev>=38,
                   report=lambda n:wire.__setitem__(0,n),between=between,**({"batch":batch} if batch else {}))
        elapsed=max(clock()-start,0.000001)
        if session is None:latest(frames,(frame,wire[0],elapsed))
        else:session.publish((frame,wire[0],elapsed))
        between()
        if telemetry_view is not None and telemetry_read is not None and clock()>=telemetry_due:
            epoch,online,_=session.snapshot()
            if online:
                try:
                    telemetry_view.publish_telemetry(epoch,telemetry_read())
                    telemetry_due=clock()+5
                except (CommandRejected,ValueError):
                    # Older firmware or malformed optional data: keep KVM alive.
                    telemetry_view.publish_telemetry(epoch,None)
                    telemetry_due=clock()+30
        delay=max(0,min_interval-(clock()-start))
        if not pad_service and interface is None:stop.wait(delay)
        else:
            while delay>0 and not stop.is_set():
                interval=min(delay,0.020 if interface is not None else 0.075)
                stop.wait(interval);delay-=interval
                if not stop.is_set():
                    if session:session.expire_browser()
                    if pad_service:pad_service.tick(client,clock())
                    if interface is not None:
                        epoch,online,_=session.snapshot()
                        if online:interface.service_one(client,epoch)
    if pad_service:pad_service.release(client)

def transfer_window(requests,send,receive):
    # Bounded outstanding queue, same management channel, ordered receipts.
    if not 1<=len(requests)<=4:raise ValueError("invalid transfer window")
    for raw,_ in requests:send(raw)
    return [receive(seq) for _,seq in requests]

def interface_transfer(raw,sequence,send,receive,clock=time.monotonic):
    """One bounded EXUI transfer on the existing USB worker and endpoints.

    Ordinary screenshots retain their established transport timeouts. This
    small optional request cannot occupy their owner for a 15-second read.
    A timeout propagates to the existing session failure policy; no replay.
    """
    deadline=clock()+1.5
    send(raw,500)
    remaining=deadline-clock()
    if remaining<=0:raise TimeoutError("shared interface USB deadline after send")
    result=receive(sequence,max(1,min(1500,int(remaining*1000))))
    if clock()>deadline:raise TimeoutError("shared interface USB receipt after deadline")
    return result

def worker(vid,pid,key,stop,commands,frames,notify,pad=None,power=None,session=None):
    session=session or SessionState(commands,frames,pad,power)
    pin=DevicePin()
    try:
        import usb.core,usb.util
        try:
            import libusb_package
            backend=libusb_package.get_libusb1_backend()
        except ImportError:backend=None
    except Exception as e:
        notify(f"USB backend unavailable: {e}");stop.set();return
    def attempt():
        dev=intf=None;claimed=False
        if power is not None:power.new_session()
        try:
            devices=list(usb.core.find(find_all=True,idVendor=vid,idProduct=pid,backend=backend))
            dev=pin.select(devices);intf=select_interface(dev.get_active_configuration())
            usb.util.claim_interface(dev,intf.bInterfaceNumber);claimed=True
            gen=secrets.randbelow(0xffffffff)+1
            def send(raw,timeout=5000):
                if dev.write(1,raw,timeout=timeout)!=SLOT:raise IOError("short USB write")
            def receive(seq,timeout=15000):
                return reply(bytes(dev.read(0x81,SLOT,timeout=timeout)),gen,seq)
            def exchange(raw,seq):
                if raw[24:28]==INTERFACE_OPCODE.to_bytes(4,"little"):
                    return interface_transfer(raw,seq,send,receive)
                send(raw);return receive(seq)
            def read_window(requests):
                return transfer_window(requests,send,receive)
            client=Client(exchange,key,gen,read_window);client.open()
            capture_loop(client,stop,commands,frames,notify,pad=pad,power=power,session=session)
        finally:
            session.reset()
            if dev is not None:
                try:
                    if claimed:usb.util.release_interface(dev,intf.bInterfaceNumber)
                except usb.core.USBError:pass
                finally:
                    try:usb.util.dispose_resources(dev)
                    except usb.core.USBError:pass
    # Only transport disappearance/I/O failures are automatically retried.
    # Protocol, authorization and device-identity errors stop the session.
    run_reconnect(attempt,stop,session,pin,notify,lambda e:isinstance(e,OSError) and not isinstance(e,InterruptedError))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid",required=True,type=lambda s:int(s,0))
    p.add_argument("--pid",required=True,type=lambda s:int(s,0))
    p.add_argument("--key",required=True,type=Path)
    p.add_argument("--http-port",type=int,help="optional loopback web console")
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
    ready=False;photo=None;pad=PadState();power=PowerPanel()
    view=None;gateway=None
    if a.http_port is not None:
        from meapi_http import GatewayView,start_gateway,stop_gateway
        view=GatewayView()
    session=SessionState(commands,frames,pad,power,view);displayed_epoch=-1
    from tkinter import messagebox
    powerbar=tk.Frame(root);powerbar.pack(fill="x")
    power_status=tk.Label(root,text="Not connected");power_status.pack()
    power_buttons=[]
    def confirm_power(action):
        if stop.is_set() or not ready or power.status()[0]!="ready":return
        epoch=displayed_epoch
        if messagebox.askyesno("Confirm power action",ACTIONS[action]+"? The KVM connection may close.",parent=root):
            session.submit_power(epoch,action)
    for action,name in ACTIONS.items():
        b=tk.Button(powerbar,text=name,state="disabled",command=lambda a=action:confirm_power(a))
        b.pack(side="left",padx=4,pady=4);power_buttons.append(b)
    def click(e):
        if not ready or stop.is_set() or power.status()[0] in ('queued','sending','ack','unknown'):return
        pt=map_point(e.x,e.y,WIDTH//2,HEIGHT//2)
        if pt:
            if not session.click(displayed_epoch,pt):label.configure(text="Input discarded; session changed or queue full")
    def focus_click(e):
        if session.arm_keyboard(displayed_epoch):canvas.focus_set()
        click(e)
    def key(e,down):
        k=e.keysym if len(e.keysym)>1 else e.keysym.lower()
        if not ready or stop.is_set() or power.status()[0] in ('queued','sending','ack','unknown'):return
        if session.key(displayed_epoch,k,down):return "break"
    canvas.bind("<Button-1>",focus_click)
    canvas.bind("<KeyPress>",lambda e:key(e,True))
    canvas.bind("<KeyRelease>",lambda e:key(e,False))
    canvas.bind("<FocusOut>",lambda e:session.disarm_keyboard())
    tk.Label(root,text="Click image for focus | WASD / FHTG sticks | arrows D-pad | J/K/U/I A/B/X/Y | Q/E L/R | Z/C ZL/ZR | Enter: Plus | Backspace: Minus").pack()
    def poll():
        nonlocal ready,photo,displayed_epoch
        epoch,online,visible=session.snapshot()
        if epoch!=displayed_epoch or not online:
            ready=False;canvas.itemconfigure(image_id,image="");photo=None
        try:
            frame_epoch,frame,n,dt=frames.get_nowait()
            if not session.show(frame_epoch):raise queue.Empty
            displayed_epoch=frame_epoch
            photo=tk.PhotoImage(data=frame,format="PPM").subsample(2,2)
            canvas.itemconfigure(image_id,image=photo);ready=True
            label.configure(text=f"Frame {dt:.2f}s | {n:,} wire bytes | {1/dt:.2f} capture FPS")
        except queue.Empty:pass
        try:label.configure(text=messages.get_nowait())
        except queue.Empty:pass
        if stop.is_set():ready=False
        state,msg=power.status();power_status.configure(text=msg)
        for b in power_buttons:b.configure(state="normal" if state=="ready" and ready and not stop.is_set() else "disabled")
        root.after(30,poll)
    t=threading.Thread(target=worker,args=(a.vid,a.pid,key,stop,commands,frames,notify,pad,power,session))
    def close():pad.clear();stop.set();root.destroy()
    root.protocol("WM_DELETE_WINDOW",close)
    try:
        if view is not None:
            gateway=start_gateway(a.http_port,view)
            server,_=gateway
            print(f"MEAPI console: http://{server.authority}/",flush=True)
        t.start();root.after(30,poll)
        root.mainloop()
    finally:
        stop.set()
        if gateway is not None:stop_gateway(*gateway)
        if t.is_alive():t.join()

if __name__=="__main__":main()
