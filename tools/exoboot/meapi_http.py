#!/usr/bin/env python3
"""Loopback-only, read-only MEAPI HTTP view; no independent USB ownership."""
import argparse
import hmac
import json
import secrets
import struct
import threading
import time
import zlib
from pathlib import Path
from http.server import HTTPServer, BaseHTTPRequestHandler

WIDTH,HEIGHT=1280,720
PPM_HEADER=b"P6\n1280 720\n255\n"
WEB_ROOT=Path(__file__).resolve().parent/"web"
ASSETS={"/":("index.html","text/html; charset=utf-8"),"/console.css":("console.css","text/css; charset=utf-8"),"/console.js":("console.js","text/javascript; charset=utf-8")}
WEB_CSP="default-src 'none'; script-src 'self'; style-src 'self'; img-src blob:; connect-src 'self'; form-action 'none'; base-uri 'none'; frame-ancestors 'none'"
CAPABILITIES={"status":True,"snapshot":True,"input":False,"power":False,"update":False,"websocket":False}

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
    def __init__(self,demo=False):
        self.lock=threading.Lock()
        self.demo=demo;self.epoch=0;self.online=False;self.frame=None
        self.number=0;self.cached=None
    def reset(self,epoch):
        with self.lock:
            self.epoch=epoch;self.online=False;self.frame=None;self.cached=None;self.number=0
    def connected(self,epoch):
        with self.lock:
            if self.epoch==epoch:self.online=True
    def publish(self,epoch,frame):
        raw,wire,elapsed=frame
        if not isinstance(raw,bytes) or not raw.startswith(PPM_HEADER) or len(raw)!=len(PPM_HEADER)+WIDTH*HEIGHT*3:
            return
        with self.lock:
            if self.online and self.epoch==epoch:
                self.number+=1;self.frame=(raw,wire,elapsed,time.monotonic());self.cached=None
    def status(self):
        with self.lock:
            frame=self.frame
            return {"api_version":1,"source":"demo" if self.demo else "desktop-session",
                    "connected":self.online,"epoch":self.epoch,"frame_id":self.number,
                    "frame_available":frame is not None,"width":WIDTH,"height":HEIGHT,
                    "frame_age_ms":round((time.monotonic()-frame[3])*1000) if frame else None,
                    "wire_bytes":frame[1] if frame else None,
                    "capture_ms":round(frame[2]*1000) if frame else None,
                    "capabilities":dict(CAPABILITIES)}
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

class LocalHTTP(HTTPServer):
    allow_reuse_address=False
    def __init__(self,port,view,token):
        if not isinstance(port,int) or not 0<=port<=65535:raise ValueError("invalid port")
        if not isinstance(token,str) or len(token)<32 or not token.isascii():raise ValueError("invalid API token")
        self.view=view;self.token=token
        super().__init__(("127.0.0.1",port),Handler)
        self.authority=f"127.0.0.1:{self.server_port}"
    def get_request(self):
        sock,addr=super().get_request();sock.settimeout(3);return sock,addr

class Handler(BaseHTTPRequestHandler):
    protocol_version="HTTP/1.0"
    server_version="MEAPI-HTTP/1"
    sys_version=""
    def log_message(self,*args):pass
    def respond(self,status,data,kind="application/json",extra=(),csp="default-src 'none'; frame-ancestors 'none'"):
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
    def allowed(self,authenticate=True):
        if self.headers.get_all("Host")!=[self.server.authority]:
            self.error_json(403,"invalid host");return False
        origin=self.headers.get_all("Origin")
        if origin is not None and origin!=["http://"+self.server.authority]:
            self.error_json(403,"invalid origin");return False
        auth=self.headers.get_all("Authorization")
        if authenticate and (not auth or len(auth)!=1 or not hmac.compare_digest(auth[0].encode("utf-8"),("Bearer "+self.server.token).encode("ascii"))):
            self.error_json(401,"authorization required");return False
        if self.headers.get_all("Transfer-Encoding") or self.headers.get_all("Content-Length") not in (None,["0"]):
            self.error_json(400,"request body not accepted");return False
        return True
    def do_GET(self):
        asset=ASSETS.get(self.path)
        if asset:
            if not self.allowed(authenticate=False):return
            name,kind=asset
            try:data=(WEB_ROOT/name).read_bytes()
            except OSError:self.error_json(503,"console asset missing");return
            self.respond(200,data,kind,csp=WEB_CSP);return
        if not self.allowed():return
        if self.path=="/api/v1/status":
            self.respond(200,json.dumps(self.server.view.status(),allow_nan=False).encode())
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
    token=secrets.token_urlsafe(32)
    server=LocalHTTP(port,view,token)
    thread=threading.Thread(target=server.serve_forever,kwargs={"poll_interval":0.2},name="MEAPI HTTP")
    thread.start()
    return server,thread,token

def stop_gateway(server,thread):
    server.shutdown();server.server_close();thread.join()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--demo",action="store_true",required=True,help="synthetic frame, no hardware access")
    p.add_argument("--port",type=int,default=8765)
    a=p.parse_args()
    view=GatewayView(demo=True);view.connected(0)
    raw=PPM_HEADER+b"".join(bytes((x*255//WIDTH,y*255//HEIGHT,90)) for y in range(HEIGHT) for x in range(WIDTH))
    view.publish(0,(raw,0,0.0))
    server,thread,token=start_gateway(a.port,view)
    print(f"Demo console: http://{server.authority}/\nBearer token: {token}",flush=True)
    try:
        while thread.is_alive():thread.join(0.5)
    except KeyboardInterrupt:pass
    finally:stop_gateway(server,thread)

if __name__=="__main__":main()
