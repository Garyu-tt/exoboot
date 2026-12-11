# Bounded local WebSocket adapter; use the upstream RFC6455 implementation.
import json
import struct

try:
    from websockets.server import ServerProtocol
    from websockets.http11 import Request
    from websockets.datastructures import Headers
    from websockets.frames import Opcode
    from websockets.protocol import State
    AVAILABLE=True
except ImportError:
    AVAILABLE=False

LIMIT=4*1024*1024

def packet(status,png):
    meta=json.dumps(status,allow_nan=False,separators=(",",":")).encode("utf-8")
    if len(meta)>4096 or len(png)>LIMIT:raise ValueError("stream packet bounds")
    return struct.pack(">4sI",b"MEF1",len(meta))+meta+png

def stream(handler):
    server=handler.server
    if not AVAILABLE:
        handler.error_json(503,"WebSocket dependency unavailable");return
    if handler.request_version!="HTTP/1.1" or handler.headers.get_all("Origin")!=["http://"+server.authority]:
        handler.error_json(403,"same-origin WebSocket required");return
    if not server.stream_slots.acquire(blocking=False):
        handler.error_json(503,"stream capacity reached");return
    proto=ServerProtocol(origins=["http://"+server.authority],max_size=512)
    owner=object();session=server.view.control_session
    def flush():
        for data in proto.data_to_send():
            if data:handler.connection.sendall(data)
    def credit():
        while not server.stopping.is_set() and proto.state is State.OPEN:
            data=handler.rfile.read1(4096)
            if not data:return None
            proto.receive_data(data);flush()
            requests=[]
            for ev in proto.events_received():
                if ev.opcode in (Opcode.TEXT,Opcode.BINARY,Opcode.CONT):
                    if ev.opcode!=Opcode.TEXT or not ev.fin:
                        proto.fail(1008,"read-only stream credits");flush();return None
                    requests.append(bytes(ev.data))
            if len(requests)>1:
                proto.fail(1008,"one credit at a time");flush();return None
            if requests:return requests[0]
        return None
    try:
        request=Request(handler.path,Headers(list(handler.headers.raw_items())))
        proto.receive_data(request.serialize())
        events=proto.events_received()
        if len(events)!=1 or not isinstance(events[0],Request):
            handler.error_json(400,"invalid WebSocket handshake");return
        response=proto.accept(events[0])
        handler.close_connection=True
        proto.send_response(response);flush()
        if response.status_code!=101:return
        last=None;revision=-1
        while not server.stopping.is_set() and proto.state is State.OPEN:
            mode=credit()
            if mode is None:break
            result="observer";power_result=None
            if mode not in (b"next",b"status"):
                try:
                    request=json.loads(mode)
                    if not isinstance(request,dict):raise ValueError("invalid control request")
                    if set(request)=={"mode","epoch","action"} and request["mode"]=="power":
                        if session is None or last is None or request["epoch"]!=last[0]:
                            power_result="unavailable"
                        else:power_result=session.browser_power(owner,request["epoch"],request["action"])
                    elif set(request)=={"mode","epoch","claim","keys","point"} and request["mode"]=="next":
                        if session is None or last is None or request["epoch"]!=last[0]:
                            result="unavailable"
                        else:
                            result=session.browser_control(owner,request["epoch"],request["claim"],request["keys"],request["point"])
                            if result not in ("active","queue-full"):session.browser_release(owner)
                    else:raise ValueError("invalid control request")
                except (ValueError,TypeError,UnicodeError):
                    proto.fail(1008,"invalid control request");flush();break
                mode=b"next"
            elif session is not None:session.browser_release(owner)
            status,png,revision=server.view.stream_record(last,revision,mode==b"next",0.075 if session is not None and session.browser_owned(owner) else 0.5)
            status["control"]=result if session is not None and session.browser_owned(owner) else ("observer" if result=="active" else result)
            if power_result is not None:status["power_request"]=power_result
            proto.send_binary(packet(status,png));flush()
            if png:last=(status["epoch"],status["frame_id"])
            elif not status["connected"] or not status["frame_available"]:last=None
    except (OSError,ValueError,EOFError):
        pass
    finally:
        if session is not None:session.browser_release(owner)
        server.stream_slots.release()
