import sys,queue,unittest,threading,time,http.client,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_gateway import Gateway,main
from meapi_http import PPM_HEADER,WIDTH,HEIGHT
from meapi_kvm_pad import NEUTRAL
RAW=PPM_HEADER+bytes((17,33,65))*(WIDTH*HEIGHT)

class GatewayTests(unittest.TestCase):
    def wait(self,predicate):
        deadline=time.monotonic()+3
        while not predicate():
            if time.monotonic()>=deadline:self.fail("gateway convergence timeout")
            time.sleep(.01)
    def status(self,authority):
        c=http.client.HTTPConnection(authority,timeout=2)
        try:
            c.request("GET","/api/v1/status")
            res=c.getresponse();self.assertEqual(res.status,200)
            return json.loads(res.read())
        finally:c.close()
    def test_one_worker_and_lifecycle(self):
        calls=[]
        def fake(vid,pid,key,stop,commands,frames,notify,pad,power,session):
            calls.append((vid,pid,key))
            session.connected(browser_input=True);pad.enable(True)
            notify("Synthetic owner ready")
            session.publish((RAW,76,.1))
            stop.wait(3)
        g=Gateway(0,1,2,b"x"*32,worker_fn=fake)
        self.addCleanup(g.close)
        a=g.start();self.wait(lambda:g.view.status()["frame_available"])
        status=self.status(a)
        self.assertEqual(status["source"],"headless-session")
        self.assertEqual(status["message"],"Synthetic owner ready")
        self.assertEqual(status["wire_bytes"],76)
        self.assertEqual(calls,[(1,2,b"x"*32)])
        with self.assertRaises(RuntimeError):g.start()
        g.close();g.close()
        self.assertFalse(g.thread.is_alive());self.assertFalse(g.view.status()["connected"])
        self.assertEqual(g.pad.snapshot(),NEUTRAL)
    def test_demo_does_not_call_usb_worker(self):
        def forbidden(*args):raise AssertionError("demo attempted USB")
        g=Gateway(0,demo=True,worker_fn=forbidden)
        self.addCleanup(g.close)
        a=g.start();self.wait(lambda:g.view.status()["frame_available"])
        self.assertEqual(self.status(a)["source"],"demo")
        n=g.view.status()["frame_id"];self.wait(lambda:g.view.status()["frame_id"]>n)
        self.assertFalse(g.view.status()["capabilities"]["power"])
    def test_bind_failure_does_not_start_worker(self):
        g=Gateway(0,demo=True);self.addCleanup(g.close);g.start()
        other=Gateway(g.http[0].server_port,demo=True);self.addCleanup(other.close)
        with self.assertRaises(OSError):other.start()
        self.assertIsNone(other.thread)
    def test_invalid_cli(self):
        import contextlib,io
        for argv in ([],["--demo","--vid","1"],["--demo","--port","65536"],["--vid","1","--pid","2"]):
            with contextlib.redirect_stderr(io.StringIO()),self.assertRaises(SystemExit) as cm:main(argv)
            self.assertEqual(cm.exception.code,2)

    def test_terminal_worker_failure_exit_status(self):
        import contextlib,io
        from unittest.mock import patch
        def failed(*args):raise RuntimeError("synthetic terminal failure")
        g=Gateway(0,1,2,b"x"*32,worker_fn=failed)
        with patch("meapi_gateway.Gateway",return_value=g), contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as stderr:
            self.assertEqual(main(["--demo","--port","0"]),1)
        self.assertIn("synthetic terminal failure",stderr.getvalue())
        self.assertFalse(g.thread.is_alive())
        self.assertIsNone(g.http)
    def test_main_requested_shutdown(self):
        import contextlib,io
        from unittest.mock import patch
        g=Gateway(0,demo=True)
        original=g.start
        def interrupted():
            original()
            raise KeyboardInterrupt
        with patch("meapi_gateway.Gateway",return_value=g), patch.object(g,"start",side_effect=interrupted), contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(main(["--demo","--port","0"]),0)
        self.assertFalse(g.thread.is_alive());self.assertIsNone(g.http)
