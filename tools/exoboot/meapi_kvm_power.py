# Local confirmation, one-shot power requests; no USB I/O on UI thread.
import threading,time
ACTIONS={4:"Reload Exoboot",5:"Restart console",6:"Power off"}
TTL=5.0
class PowerPanel:
    def __init__(self):
        self.lock=threading.Lock();self.state="offline";self.text="Not connected";self.pending=None;self.last_outcome=""
    def status(self):
        with self.lock:return self.state,self.text+(" | Previous: "+self.last_outcome if self.last_outcome else "")
    def new_session(self):
        with self.lock:
            if self.state in ("ack","unknown","failed"):self.last_outcome=self.text
            self.pending=None;self.state="offline";self.text="Establishing new USB session"
    def connected(self,allowed):
        with self.lock:
            if self.state not in ("offline","ready","blocked"):return
            self.state="ready" if allowed else "blocked"
            self.text="Power controls available" if allowed else "Power unavailable in current firmware state"
    def submit(self,action,now=None):
        if action not in ACTIONS:raise ValueError("unknown power action")
        with self.lock:
            if self.state!="ready":return False
            self.pending=(action,time.monotonic() if now is None else now)
            self.state="queued";self.text=ACTIONS[action]+": waiting for USB worker"
            return True
    def take(self,now):
        with self.lock:
            if self.state!="queued":return None
            action,at=self.pending;self.pending=None
            if not 0<=now-at<TTL:
                self.state="ready";self.text="Request expired; nothing sent";return None
            self.state="sending";self.text=ACTIONS[action]+": checking availability"
            return action,at
    def finish(self,state,message):
        with self.lock:self.pending=None;self.state=state;self.text=message
    def disconnected(self):
        with self.lock:
            self.pending=None
            if self.state not in ("ack","unknown","failed"):
                self.state="offline";self.text="Disconnected; queued actions discarded"
def service_power(panel,client,stop,release,clock=time.monotonic):
    job=panel.take(clock())
    if job is None:return False
    action,at=job
    try:
        release()
        _,_,_,allowed=client.info()
    except Exception:
        panel.finish("failed","Preflight failed; power action not sent");raise
    if stop.is_set() or not 0<=clock()-at<TTL:
        panel.finish("failed","Cancelled or expired; power action not sent");return False
    if not allowed:
        panel.finish("blocked","Firmware currently denies power operations");return False
    try:client.power(action)
    except Exception:
        panel.finish("unknown","No valid power ACK; outcome unknown. No automatic retry.");raise
    panel.finish("ack",ACTIONS[action]+": ACK received; completion not verified")
    return True
