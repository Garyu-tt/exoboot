# Session isolation and reconnect policy; no device I/O in the UI thread.
import queue,threading,time
from meapi_kvm_pad import BUTTONS,STICKS
from meapi_kvm_power import ACTIONS
from meapi_interface import InterfaceBroker

BROWSER_TTL=1.5

class DeviceAbsent(OSError):pass
class ReconnectRequested(InterruptedError):pass

def drain(q):
    while True:
        try:q.get_nowait()
        except queue.Empty:return

def device_path(dev):
    try:
        bus=dev.bus;ports=tuple(dev.port_numbers or ())
        return (bus,ports) if bus is not None and ports else None
    except (AttributeError,NotImplementedError,OSError,TypeError):return None

class DevicePin:
    def __init__(self):self.bound=False;self.path=None
    def select(self,devices):
        if not devices:raise DeviceAbsent("Selected USB device absent")
        if len(devices)!=1:raise ValueError("Multiple matching USB devices; refusing selection")
        dev=devices[0];path=device_path(dev)
        if self.bound:
            if self.path is None:raise ValueError("No stable USB port identity; reopen viewer manually")
            if path!=self.path:raise ValueError("USB port identity changed; reopen viewer manually")
        else:self.bound=True;self.path=path
        return dev
    def can_retry(self):return not self.bound or self.path is not None

class SessionState:
    def __init__(self,commands,frames,pad,power,view=None):
        self.lock=threading.Lock();self.epoch=0;self.online=False;self.visible=False;self.keyboard_armed=False
        self.commands=commands;self.frames=frames;self.pad=pad;self.power=power;self.view=view
        self.browser_owner=None;self.browser_until=0;self.browser_input=False
        self.interface=InterfaceBroker()
        if self.view:
            self.view.control_session=self
            self.view.interface=self.interface
    def _release_browser(self):
        self.browser_owner=None;self.browser_until=0
        drain(self.commands)
        if self.pad:self.pad.clear()
    def _expire_browser(self,now):
        if self.browser_owner is not None and now>=self.browser_until:self._release_browser()
    def expire_browser(self):
        with self.lock:self._expire_browser(time.monotonic())
    def browser_release(self,owner):
        with self.lock:
            if self.browser_owner is owner:self._release_browser()
    def browser_control(self,owner,epoch,claim,keys,point=None,now=None):
        if now is None:now=time.monotonic()
        if (type(epoch) is not int or type(claim) is not bool or not isinstance(keys,list)
            or len(keys)>24 or any(type(k) is not str or k not in BUTTONS.keys()|STICKS for k in keys)
            or len(set(keys))!=len(keys)):
            raise ValueError("invalid browser input")
        if point is not None and (not isinstance(point,list) or len(point)!=2 or
            any(type(v) is not int for v in point) or not (0<=point[0]<1280 and 0<=point[1]<720)):
            raise ValueError("invalid browser point")
        with self.lock:
            self._expire_browser(now)
            if not self.online or not self.browser_input or epoch!=self.epoch or not self.pad:
                return "unavailable"
            if self.power and self.power.status()[0] in ("queued","sending","ack","unknown"):
                return "unavailable"
            if self.browser_owner is not owner:
                if not claim or self.browser_owner is not None:return "busy"
                if keys or point is not None:return "claim-first"
                self.keyboard_armed=False;self.pad.clear();drain(self.commands)
                self.browser_owner=owner
            self.browser_until=now+BROWSER_TTL
            self.pad.replace(keys)
            if point is not None:
                try:self.commands.put_nowait(tuple(point))
                except queue.Full:return "queue-full"
            return "active"
    def browser_power(self,owner,epoch,action):
        if type(epoch) is not int or type(action) is not int or action not in ACTIONS:
            raise ValueError("invalid power request")
        with self.lock:
            self._expire_browser(time.monotonic())
            if not self.online or epoch!=self.epoch or self.power is None:return "unavailable"
            if self.browser_owner is not None and self.browser_owner is not owner:return "busy"
            if not self.power.submit(action):return "unavailable"
            self.keyboard_armed=False;self._release_browser()
            return "queued"
    def _power_busy(self):
        return self.power is not None and self.power.status()[0] in ("queued","sending","ack","unknown")
    def browser_owned(self,owner):
        with self.lock:
            self._expire_browser(time.monotonic())
            return self.browser_owner is owner
    def reset(self):
        with self.lock:
            self.epoch+=1;self.online=False;self.visible=False;self.keyboard_armed=False
            self.interface.reset(self.epoch)
            self._release_browser();self.browser_input=False
            drain(self.commands);drain(self.frames)
            if self.pad:self.pad.enable(False)
            if self.power:self.power.disconnected()
            if self.view:self.view.reset(self.epoch)
    def connected(self,browser_input=False):
        with self.lock:
            self.online=True;self.browser_input=browser_input
            if self.view:self.view.connected(self.epoch,browser_input)
    def snapshot(self):
        with self.lock:return self.epoch,self.online,self.visible
    def publish(self,frame):
        with self.lock:
            if not self.online:return
            drain(self.frames);self.frames.put_nowait((self.epoch,*frame))
            if self.view:self.view.publish(self.epoch,frame)
    def show(self,epoch):
        with self.lock:
            self.visible=self.online and epoch==self.epoch
            return self.visible
    def click(self,epoch,point):
        with self.lock:
            self._expire_browser(time.monotonic())
            if self._power_busy() or self.browser_owner is not None or not self.online or not self.visible or epoch!=self.epoch:return False
            try:self.commands.put_nowait(point);return True
            except queue.Full:return False
    def arm_keyboard(self,epoch):
        with self.lock:
            self._expire_browser(time.monotonic())
            if self._power_busy() or self.browser_owner is not None or not self.online or not self.visible or epoch!=self.epoch:return False
            self.keyboard_armed=True;return True
    def disarm_keyboard(self):
        with self.lock:
            self.keyboard_armed=False
            if self.pad and self.browser_owner is None:self.pad.clear()
    def key(self,epoch,key,down):
        with self.lock:
            self._expire_browser(time.monotonic())
            if self._power_busy() or self.browser_owner is not None or not self.online or not self.visible or epoch!=self.epoch or not self.pad or not self.keyboard_armed:return False
            return self.pad.key(key,down)
    def submit_power(self,epoch,action):
        with self.lock:
            self._expire_browser(time.monotonic())
            if self.browser_owner is not None or not self.online or not self.visible or epoch!=self.epoch or not self.power:return False
            if self.pad:self.pad.clear()
            return self.power.submit(action)

def run_reconnect(attempt,stop,session,pin,notify,retryable,delays=(1,2,4,8)):
    failures=0
    try:
        while not stop.is_set():
            session.reset()
            try:
                attempt()
                if stop.is_set():break
                # Normal return is a permanent end, not a reason to resubmit anything.
                break
            except ReconnectRequested:
                failures=0;reason="Power ACK; waiting for USB to return"
            except Exception as exc:
                if stop.is_set():break
                if not retryable(exc):
                    notify(f"Session stopped: {exc}. Reopen viewer manually.");break
                reason=f"USB unavailable: {exc}"
            finally:
                session.reset()
            if stop.is_set():break
            if not pin.can_retry():
                notify("No stable USB port identity; automatic reconnect disabled.");break
            delay=delays[min(failures,len(delays)-1)]
            failures+=1
            notify(f"{reason}. Reconnecting in {delay}s; no command replay.")
            stop.wait(delay)
    finally:
        session.reset();stop.set()
