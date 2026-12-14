#!/usr/bin/env python3
"""Loopback MEAPI HTTP observer and optional browser control stream; one USB owner."""
import argparse
import json
import struct
import threading
import time
import zlib
from pathlib import Path
from http.server import HTTPServer, BaseHTTPRequestHandler
from socketserver import ThreadingMixIn
from meapi_ws import AVAILABLE as WS_AVAILABLE,stream

WIDTH,HEIGHT=1280,720
PPM_HEADER=b"P6\n1280 720\n255\n"
WEB_ROOT=Path(__file__).resolve().parent/"web"
ASSETS={"/":("index.html","text/html; charset=utf-8"),"/console.css":("console.css","text/css; charset=utf-8"),"/console.js":("console.js","text/javascript; charset=utf-8"),"/telemetry.js":("telemetry.js","text/javascript; charset=utf-8")}
WEB_CSP="default-src 'none'; script-src 'self'; style-src 'self'; img-src blob:; connect-src 'self'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'"
CAPABILITIES={"status":True,"snapshot":True,"input":False,"power":False,"update":False,"websocket":WS_AVAILABLE}

def png_chunk(kind,data):
    return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data))

def ppm_to_png(frame):
    if not isinstance(frame,bytes) or not frame.startswith(PPM_HEADER) or len(frame)!=len(PPM_HEADER)+WIDTH*HEIGHT*3:
        raise ValueError("unexpected PPM geometry")
    rgb=memoryview(frame)[len(PPM_HEADER):]
    stride=WIDTH*3
    rows=b"".join(b"\x00"+rgb[i:i+stride].tobytes() for i in range(0,len(rgb),stride))
    return (b"\x89PNG\r\n\x1a\n"+png_chunk(b"IHDR",struct.pack(">IIBBBBB",WIDTH,HEIGHT,8,2,0,0,0))
            +png_chunk(b"IDAT",zlib.compress(rows,3))+png_chunk(b"IEND",b""))

class GatewayView:
    def __init__(self,demo=False,headless=False,runtime_profile=False,runtime_live=False,runtime_timed=False):
        self.lock=threading.Lock();self.changed=threading.Condition(self.lock);self.revision=0
        self.demo=demo;self.headless=headless;self.message="Waiting for USB session";self.epoch=0;self.online=False;self.frame=None
        self.control_session=None;self.input_supported=False
        self.number=0;self.cached=None
        self.telemetry_data=None;self.telemetry_at=None
        if runtime_live and runtime_timed:raise ValueError('choose live or timed mode')
        self.runtime_timed_enabled=bool(runtime_timed and not demo)
        self.runtime_live_enabled=bool(runtime_live and not demo)
        self.runtime_profile_enabled=bool((runtime_profile or runtime_live or runtime_timed) and not demo)
        self.runtime_profile=None
    def _changed(self):
        self.revision+=1;self.changed.notify_all()
    def set_message(self,message):
        with self.lock:self.message=message[:512];self._changed()
    def reset(self,epoch):
        with self.lock:
            self.epoch=epoch;self.online=False;self.frame=None;self.cached=None;self.number=0;self.input_supported=False
            self.telemetry_data=None;self.telemetry_at=None;self.runtime_profile=None;self._changed()
    def connected(self,epoch,browser_input=False):
        with self.lock:
            if self.epoch==epoch:
                self.online=True;self.input_supported=bool(browser_input and self.control_session is not None and WS_AVAILABLE);self._changed()
    def publish(self,epoch,frame):
        raw,wire,elapsed=frame
        if not isinstance(raw,bytes) or not raw.startswith(PPM_HEADER) or len(raw)!=len(PPM_HEADER)+WIDTH*HEIGHT*3:
            return
        with self.lock:
            if self.online and self.epoch==epoch:
                self.number+=1;self.frame=(raw,wire,elapsed,time.monotonic());self.cached=None;self._changed()
    def publish_telemetry(self,epoch,data):
        with self.lock:
            if self.online and self.epoch==epoch:
                self.telemetry_data=data
                self.telemetry_at=time.monotonic() if data is not None else None
    def publish_runtime_profile(self,epoch,data):
        # USB owner supplies an already validated terminal receipt.
        # Decimal strings preserve all 64 bits in the browser.
        with self.lock:
            if not self.online or self.epoch!=epoch or not self.runtime_profile_enabled:return
            self.runtime_profile=None if data is None else {
                "source":data["source"],"run_id":data["run_id"],
                "runtime_sha256":data["runtime_sha256"],
                "extension_sha256":data["extension_sha256"],
                "hit_attempt_percent":data["hit_attempt_percent"],
                "counters":{k:str(v) for k,v in data["counters"].items()},
                "scope":"completed ELF4 job, not live load",
                "history":data.get("history") if self.runtime_live_enabled else None,
                "timing":data.get("timing") if self.runtime_timed_enabled else None}
    def telemetry(self):
        with self.lock:
            age=round((time.monotonic()-self.telemetry_at)*1000) if self.telemetry_at is not None else None
            available=self.online and age is not None and age<15000 and self.telemetry_data is not None
            return {"api_version":1,"epoch":self.epoch,"available":bool(available),
                    "age_ms":age,"snapshot":self.telemetry_data if available else None,
                    "runtime_profile_enabled":self.runtime_profile_enabled,
                    "runtime_profile":self.runtime_profile if self.online else None}
    def _status_locked(self):
        frame=self.frame
        panel=self.control_session.power if self.control_session is not None else None
        power_state,power_message=panel.status() if panel is not None else ("offline","Power unavailable")
        return {"api_version":1,"source":"demo" if self.demo else "headless-session" if self.headless else "desktop-session",
                "message":self.message,
                "connected":self.online,"epoch":self.epoch,"frame_id":self.number,
                "frame_available":frame is not None,"width":WIDTH,"height":HEIGHT,
                "frame_age_ms":round((time.monotonic()-frame[3])*1000) if frame else None,
                "wire_bytes":frame[1] if frame else None,
                "capture_ms":round(frame[2]*1000) if frame else None,
                "power_state":power_state,"power_message":power_message,
                "capabilities":dict(CAPABILITIES,input=self.input_supported,power=bool(WS_AVAILABLE and self.online and power_state=="ready"))}
    def status(self):
        with self.lock:return self._status_locked()
    def snapshot(self):
        with self.lock:
            if not self.online or self.frame is None:return None
            epoch,number,raw=self.epoch,self.number,self.frame[0]
            if self.cached is not None:return epoch,number,self.cached
        data=ppm_to_png(raw)
        with self.lock:
            if not self.online or self.epoch!=epoch:return None
            if self.number==number:self.cached=data
        return epoch,number,data

    def stream_record(self,last,revision,want_image,wait=0.5):
        with self.changed:
            # One latest-frame slot; do not encode old frames for a slow viewer.
            if revision==self.revision and (not want_image or last==(self.epoch,self.number) or not self.frame):
                self.changed.wait(timeout=wait)
            status=self._status_locked();rev=self.revision
            key=(self.epoch,self.number)
            if not want_image or not self.online or not self.frame or last==key:
                return status,b"",rev
            raw=self.frame[0];data=self.cached
        if data is None:data=ppm_to_png(raw)
        with self.lock:
            if not self.online or self.epoch!=key[0]:return self._status_locked(),b"",self.revision
            if self.number==key[1]:self.cached=data
        return status,data,rev

class LocalHTTP(ThreadingMixIn,HTTPServer):
    # Bound handlers and long-lived stream connections separately.
    daemon_threads=True
    block_on_close=False
    def process_request(self,request,address):
        if not self.handler_slots.acquire(blocking=False):
            self.shutdown_request(request);return
        try:super().process_request(request,address)
        except BaseException:
            self.handler_slots.release();raise
    def process_request_thread(self,request,address):
        try:super().process_request_thread(request,address)
        finally:self.handler_slots.release()

    allow_reuse_address=False
    def __init__(self,port,view):
        if not isinstance(port,int) or not 0<=port<=65535:raise ValueError("invalid port")
        self.view=view;self.handler_slots=threading.BoundedSemaphore(8)
        self.stream_slots=threading.BoundedSemaphore(3);self.stopping=threading.Event()
        super().__init__(("127.0.0.1",port),Handler)
        self.authority=f"127.0.0.1:{self.server_port}"
    def get_request(self):
        sock,addr=super().get_request();sock.settimeout(3);return sock,addr

class Handler(BaseHTTPRequestHandler):
    protocol_version="HTTP/1.1"
    server_version="MEAPI-HTTP/1"
    sys_version=""
    def log_message(self,*args):pass
    def respond(self,status,data,kind="application/json",extra=(),csp="default-src 'none'; frame-ancestors 'none'"):
        self.close_connection=True
        self.send_response(status)
        self.send_header("Content-Type",kind)
        self.send_header("Content-Length",str(len(data)))
        self.send_header("Cache-Control","no-store")
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("Cross-Origin-Resource-Policy","same-origin")
        self.send_header("Content-Security-Policy",csp)
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("X-Frame-Options","DENY")
        self.send_header("Connection","close")
        for k,v in extra:self.send_header(k,str(v))
        self.end_headers()
        if self.command!="HEAD":self.wfile.write(data)
    def error_json(self,status,message):
        self.respond(status,json.dumps({"error":message}).encode())
    def allowed(self):
        if self.headers.get_all("Host")!=[self.server.authority]:
            self.error_json(403,"invalid host");return False
        origin=self.headers.get_all("Origin")
        if origin is not None and origin!=["http://"+self.server.authority]:
            self.error_json(403,"invalid origin");return False
        if self.client_address[0]!="127.0.0.1":
            self.error_json(403,"loopback only");return False
        site=self.headers.get_all("Sec-Fetch-Site")
        if site is not None and site not in (["same-origin"],["none"]):
            self.error_json(403,"cross-site request");return False
        if self.headers.get_all("Transfer-Encoding") or self.headers.get_all("Content-Length") not in (None,["0"]):
            self.error_json(400,"request body not accepted");return False
        return True
    def do_GET(self):
        asset=ASSETS.get(self.path)
        if asset:
            if not self.allowed():return
            name,kind=asset
            try:data=(WEB_ROOT/name).read_bytes()
            except OSError:self.error_json(503,"console asset missing");return
            self.respond(200,data,kind,csp=WEB_CSP.replace("connect-src 'self'","connect-src 'self' ws://"+self.server.authority));return
        if not self.allowed():return
        if self.path=="/api/v1/stream":stream(self);return
        if self.path=="/api/v1/status":
            self.respond(200,json.dumps(self.server.view.status(),allow_nan=False).encode())
        elif self.path=="/api/v1/telemetry":
            self.respond(200,json.dumps(self.server.view.telemetry(),allow_nan=False).encode())
        elif self.path=="/api/v1/frame.png":
            frame=self.server.view.snapshot()
            if frame is None:self.error_json(503,"no current frame");return
            epoch,number,data=frame
            self.respond(200,data,"image/png",(("X-MEAPI-Epoch",epoch),("X-MEAPI-Frame",number)))
        else:self.error_json(404,"unknown route")
    def reject(self):
        if self.allowed():self.error_json(405,"read-only API")
    do_POST=do_PUT=do_DELETE=do_PATCH=do_OPTIONS=do_HEAD=reject

def start_gateway(port,view):
    server=LocalHTTP(port,view)
    thread=threading.Thread(target=server.serve_forever,kwargs={"poll_interval":0.2},name="MEAPI HTTP")
    thread.start()
    return server,thread

def stop_gateway(server,thread):
    server.stopping.set();server.shutdown();server.server_close();thread.join()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--demo",action="store_true",required=True,help="synthetic frame, no hardware access")
    p.add_argument("--port",type=int,default=8765)
    a=p.parse_args()
    view=GatewayView(demo=True);view.connected(0)
    raw=PPM_HEADER+b"".join(bytes((x*255//WIDTH,y*255//HEIGHT,90)) for y in range(HEIGHT) for x in range(WIDTH))
    view.publish(0,(raw,0,0.0))
    server,thread=start_gateway(a.port,view)
    print(f"Demo console: http://{server.authority}/",flush=True)
    try:
        while thread.is_alive():thread.join(0.5)
    except KeyboardInterrupt:pass
    finally:stop_gateway(server,thread)

if __name__=="__main__":main()
