# Keyboard-to-Joy-Con state; no device I/O on the Tk thread.
import threading
BUTTONS={"j":3,"k":2,"u":1,"i":0,"q":22,"e":6,"z":23,"c":7,
         "Return":9,"BackSpace":8,"Up":17,"Down":16,"Left":19,"Right":18}
STICKS={"a","d","w","s","f","h","t","g"}
NEUTRAL=(0,(2048,)*4,(0,0))
REFRESH=0.075
def report(keys):
    def axis(lo,hi):
        return 2048 if (lo in keys)==(hi in keys) else 4095 if hi in keys else 0
    buttons=sum(1<<b for k,b in BUTTONS.items() if k in keys)
    return buttons,(axis("a","d"),axis("s","w"),axis("f","h"),axis("g","t")),(0,0)

class PadState:
    def __init__(self):
        self.lock=threading.Lock();self.keys=set();self.enabled=False
    def enable(self,enabled):
        with self.lock:
            self.enabled=enabled
            if not enabled:self.keys.clear()
    def key(self,key,down):
        if key not in BUTTONS and key not in STICKS:return False
        with self.lock:
            if self.enabled and down:self.keys.add(key)
            else:self.keys.discard(key)
        return True
    def replace(self,keys):
        if not set(keys)<=BUTTONS.keys()|STICKS:raise ValueError("unknown pad key")
        with self.lock:self.keys=set(keys) if self.enabled else set()
    def clear(self):
        with self.lock:self.keys.clear()
    def snapshot(self):
        with self.lock:return report(self.keys) if self.enabled else NEUTRAL

class PadService:
    def __init__(self,state):
        self.state=state;self.last=NEUTRAL;self.sent_at=0.0
    def tick(self,client,now):
        current=self.state.snapshot()
        if current==self.last and (current==NEUTRAL or now-self.sent_at<REFRESH):
            return False
        client.gamepad(*current)
        self.last=current;self.sent_at=now
        return True
    def release(self,client):
        self.state.clear()
        if self.last!=NEUTRAL:
            client.gamepad(*NEUTRAL)
            self.last=NEUTRAL
