import sys,struct,zlib,http.client,queue,unittest,json
from unittest.mock import patch
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_http import GatewayView,PPM_HEADER,WIDTH,HEIGHT,start_gateway,stop_gateway,ppm_to_png
from meapi_reconnect import SessionState
from meapi_telemetry import decode_snapshot,decode_snapshot_page,decode_history,NA
RAW=PPM_HEADER+bytes((17,33,65))*(WIDTH*HEIGHT)
class HTTPTests(unittest.TestCase):
    def setUp(self):
        self.view=GatewayView(demo=True)
        self.server,self.thread=start_gateway(0,self.view)
        self.addCleanup(stop_gateway,self.server,self.thread)
    def req(self,path,method="GET",headers=None):
        c=http.client.HTTPConnection("127.0.0.1",self.server.server_port,timeout=4)
        h={}
        h.update(headers or {})
        try:
            c.request(method,path,headers=h);res=c.getresponse()
            return res.status,dict(res.getheaders()),res.read()
        finally:c.close()
    def test_telemetry_cache_epoch_and_access(self):
        self.view.reset(4);self.view.connected(4)
        data={"version":1,"device_ms":10,"metrics":[]}
        self.view.publish_telemetry(3,data)
        self.assertFalse(json.loads(self.req("/api/v1/telemetry")[2])["available"])
        self.view.publish_telemetry(4,data)
        payload=json.loads(self.req("/api/v1/telemetry")[2])
        self.assertEqual(payload["snapshot"],data)
        self.assertEqual(payload["epoch"],4)
        self.assertEqual(self.req("/api/v1/telemetry",headers={"Origin":"https://other.invalid"})[0],403)
        self.assertEqual(self.req("/api/v1/telemetry","POST")[0],405)
        with patch("meapi_http.time.monotonic",return_value=self.view.telemetry_at+16):
            self.assertFalse(self.view.telemetry()["available"])
        self.view.reset(5);self.view.connected(5)
        self.assertIsNone(self.view.telemetry()["snapshot"])
        self.assertEqual(self.req("/telemetry.js")[0],200)
    def test_telemetry_decoder(self):
        raw=struct.pack("<3I",1,9,100)+b"".join(
            struct.pack("<IIiI",i,90,-1234 if i==2 else 0,1) for i in range(9))
        self.assertEqual(decode_snapshot((0,1,len(raw),raw))["metrics"][2]["value"],-1.234)
        for offset,value in ((0,2),(4,10),(12,8),(24,4),(24,3)):
            bad=bytearray(raw);struct.pack_into("<I",bad,offset,value)
            with self.assertRaises(ValueError):
                decode_snapshot((0,1,len(bad),bad))
        h=struct.pack("<4IIiI",1,2,1,100,90,NA,2)
        self.assertEqual(decode_history((0,1,len(h),h),2,32)["samples"][0]["state"],"failed")
        with self.assertRaises(ValueError):
            decode_history((0,1,len(h),h),1,32)
    def test_extended_telemetry_decoder(self):
        raw=struct.pack("<3I",2,27,100)+b"".join(
            struct.pack("<IIiI",i,90,i*1000,1) for i in range(27))
        result=decode_snapshot((0,2,len(raw),raw))
        self.assertEqual(len(result["metrics"]),27)
        self.assertEqual(result["metrics"][24]["value"],24)
        self.assertEqual(result["metrics"][26]["value"],26000)
        for offset,value in ((0,1),(4,9),(428,25),(440,4)):
            bad=bytearray(raw);struct.pack_into("<I",bad,offset,value)
            with self.assertRaises(ValueError):
                decode_snapshot((0,2,len(bad),bad))
        with self.assertRaises(ValueError):
            decode_snapshot((0,1,len(raw),raw))
        h=struct.pack("<4IIiI",1,26,1,100,90,7,1)
        self.assertEqual(decode_history((0,1,len(h),h),26,32)["samples"][0]["raw"],7)
    def test_v3_telemetry_decoder(self):
        raw=struct.pack("<3I",3,30,100)+b"".join(
            struct.pack("<IIiI",i,90,2500 if i==29 else 0,1) for i in range(30))
        result=decode_snapshot((0,3,len(raw),raw))
        self.assertEqual(len(result["metrics"]),30)
        self.assertEqual(result["metrics"][29]["value"],0.25)
        self.assertEqual(result["metrics"][27]["unit"],"count")
        for offset,value in ((0,2),(4,27),(476,28),(488,4)):
            bad=bytearray(raw);struct.pack_into("<I",bad,offset,value)
            with self.assertRaises(ValueError):
                decode_snapshot((0,3,len(bad),bad))
        for version in (1,2,4):
            with self.assertRaises(ValueError):
                decode_snapshot((0,version,len(raw),raw))
    def test_v4_telemetry_pages(self):
        def frame(start,count,generation):
            raw=struct.pack("<6I",4,31,start,count,generation,100)+b"".join(
                struct.pack("<IIiI",i,90,i,1) for i in range(start,start+count))
            return (0,4,len(raw),raw)
        first=decode_snapshot_page(frame(0,29,7),0)
        last=decode_snapshot_page(frame(29,2,7),29,7)
        self.assertEqual([r["id"] for r in first["metrics"]+last["metrics"]],list(range(31)))
        self.assertEqual(last["metrics"][-1]["name"],"ACTMON BPMP weighted count")
        for bad,offset,anchor in ((frame(29,2,8),29,7),(frame(29,2,7),28,7),
                                  (frame(0,28,7),0,None),(frame(0,30,7),0,None)):
            with self.assertRaises(ValueError):
                decode_snapshot_page(bad,offset,anchor)
    def test_local_access_and_scope(self):
        self.assertEqual(self.server.server_address[0],"127.0.0.1")
        self.assertEqual(self.req("/api/v1/status")[0],200)
        self.assertEqual(self.req("/api/v1/status",headers={"Sec-Fetch-Site":"cross-site"})[0],403)
        self.assertEqual(self.req("/api/v1/status",headers={"Sec-Fetch-Site":"same-origin"})[0],200)
        self.assertEqual(self.req("/api/v1/status",headers={"Host":"other.invalid"})[0],403)
        self.assertEqual(self.req("/api/v1/status",headers={"Origin":"https://other.invalid"})[0],403)
        self.assertEqual(self.req("/api/v1/status",headers={"Origin":"http://"+self.server.authority})[0],200)
        self.assertEqual(self.req("/api/v1/status?token=abc")[0],404)
        self.assertEqual(self.req("/api/v1/status",headers={"Content-Length":"1"})[0],400)
    def test_read_only(self):
        for method in ("POST","PUT","DELETE","PATCH","OPTIONS","HEAD"):
            self.assertEqual(self.req("/api/v1/status",method)[0],405)
        self.assertEqual(self.req("/api/v1/power")[0],404)
        self.assertEqual(self.req("/api/v1/frame.png")[0],503)
    def test_status_and_frame(self):
        import json
        self.view.connected(0);self.view.publish(0,(RAW,76,.2))
        code,h,body=self.req("/api/v1/status")
        self.assertEqual(code,200);self.assertEqual(h["Cache-Control"],"no-store")
        self.assertNotIn("Access-Control-Allow-Origin",h)
        status=json.loads(body);self.assertEqual(status["source"],"demo")
        self.assertEqual(status["wire_bytes"],76);self.assertFalse(status["capabilities"]["power"])
        code,h,png=self.req("/api/v1/frame.png")
        self.assertEqual((code,h["Content-Type"],h["X-MEAPI-Frame"]),(200,"image/png","1"))
        self.assertEqual(png,ppm_to_png(RAW))
        self.assertEqual(png[:8],b"\x89PNG\r\n\x1a\n")
        i=8;data=b""
        while i<len(png):
            n,=struct.unpack_from(">I",png,i);kind=png[i+4:i+8];part=png[i+8:i+8+n]
            self.assertEqual(struct.unpack_from(">I",png,i+8+n)[0],zlib.crc32(kind+part))
            if kind==b"IDAT":data+=part
            i+=12+n
        self.assertEqual(zlib.decompress(data),(b"\0"+bytes((17,33,65))*WIDTH)*HEIGHT)
    def test_epoch_and_mirror(self):
        q=queue.Queue(1);s=SessionState(queue.Queue(),q,None,None,self.view)
        s.reset();s.connected();e=s.epoch;s.publish((RAW,7,.1))
        self.assertEqual(q.qsize(),1)
        self.assertEqual(self.req("/api/v1/frame.png")[0],200)
        self.assertEqual(q.qsize(),1)
        s.reset();s.connected();self.view.publish(e,(RAW,9,.1))
        self.assertEqual(self.req("/api/v1/frame.png")[0],503)
        s.publish((RAW,8,.2));self.assertEqual(self.req("/api/v1/frame.png")[1]["X-MEAPI-Epoch"],str(s.epoch))
    def test_invalid_frame(self):
        self.view.connected(0);self.view.publish(0,(b"invalid",0,0))
        self.assertEqual(self.req("/api/v1/frame.png")[0],503)
        with self.assertRaises(ValueError):ppm_to_png(RAW[:-1])

    def test_local_shell_and_data(self):
        for path,mime in (("/","text/html"),("/console.css","text/css"),("/console.js","text/javascript")):
            code,h,body=self.req(path)
            self.assertEqual(code,200)
            self.assertTrue(h["Content-Type"].startswith(mime))
            self.assertEqual(h["Cache-Control"],"no-store")
            self.assertEqual(h["X-Frame-Options"],"DENY")
            self.assertEqual(h["Referrer-Policy"],"no-referrer")
            self.assertIn("connect-src 'self'",h["Content-Security-Policy"])
            self.assertNotIn(b'Bearer token',body)
        self.assertEqual(self.req("/api/v1/frame.png")[0],503)
        self.assertEqual(self.req("/api/v1/status")[0],200)
        self.assertEqual(self.req("/",headers={"Host":"foreign.invalid"})[0],403)
        self.assertEqual(self.req("/console.js",headers={"Origin":"https://foreign.invalid"})[0],403)
        self.assertEqual(self.req("/console.css",headers={"Content-Length":"1"})[0],400)
        for path in ("/../meapi_http.py","/console.js?anything","/web/index.html"):
            self.assertEqual(self.req(path)[0],404)
