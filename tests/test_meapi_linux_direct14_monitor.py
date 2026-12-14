# SPDX-License-Identifier: GPL-2.0-only
import json
import queue
import unittest
from meapi_http import GatewayView
from meapi_kvm import capture_loop
from meapi_admin import CommandRejected, LD15_PROFILE_RUNTIME_SHA
from skrillex_profile_bus import FIELDS

def fixture():
    counters=dict.fromkeys(FIELDS,0)
    counters["calls"]=42
    counters["retired"]=(1<<64)-1
    return dict(source="authenticated-meapi-terminal-receipt",run_id=1,
        runtime_sha256=LD15_PROFILE_RUNTIME_SHA.hex(),extension_sha256="ab"*32,
        hit_attempt_percent=None,counters=counters)

class RuntimeMonitor(unittest.TestCase):
    def test_epoch_and_precision(self):
        view=GatewayView(runtime_profile=True)
        view.reset(7);view.connected(7)
        view.publish_runtime_profile(6,fixture())
        self.assertIsNone(view.telemetry()["runtime_profile"])
        view.publish_runtime_profile(7,fixture())
        response=json.loads(json.dumps(view.telemetry(),allow_nan=False))
        self.assertFalse(response["available"])
        self.assertEqual(response["runtime_profile"]["counters"]["retired"],"18446744073709551615")
        self.assertEqual(len(response["runtime_profile"]["counters"]),15)
        view.publish_telemetry(7,{"version":4})
        self.assertTrue(view.telemetry()["available"])
        view.publish_telemetry(7,None)
        self.assertIsNotNone(view.telemetry()["runtime_profile"])
        view.reset(8);view.connected(8)
        view.publish_runtime_profile(7,fixture())
        self.assertIsNone(view.telemetry()["runtime_profile"])

    def test_default_and_demo_refuse_receipts(self):
        for view in (GatewayView(),GatewayView(demo=True,runtime_profile=True)):
            view.connected(0)
            view.publish_runtime_profile(0,fixture())
            self.assertFalse(view.telemetry()["runtime_profile_enabled"])
            self.assertIsNone(view.telemetry()["runtime_profile"])

    def test_usb_worker_once_and_backoff(self):
        for enabled,fail in ((False,False),(True,False),(True,True)):
            with self.subTest(enabled=enabled,fail=fail):
                class Stop:
                    n=0
                    now=0
                    def is_set(self):return self.n>=4
                    def wait(self,delay):
                        self.n+=1;self.now+=15
                stop=Stop()
                class Session:
                    view=GatewayView(runtime_profile=enabled)
                    def connected(self,**kw):self.view.connected(0)
                    def publish(self,frame):pass
                    def expire_browser(self):pass
                    def snapshot(self):return 0,True,False
                session=Session()
                class Client:
                    reads=[]
                    def info(self):return 37,0,0,False
                    def telemetry_snapshot(self):return {"version":1}
                    def linux_direct15_profile_snapshot(self):
                        self.reads.append(stop.now)
                        if fail and len(self.reads)==1:
                            raise CommandRejected(0x21e,(2,0,0,b""))
                        return {"runtime_profile":fixture()}
                client=Client()
                capture_loop(client,stop,queue.Queue(),queue.Queue(),lambda s:None,
                    clock=lambda:stop.now,grab=lambda *a,**kw:b"frame",session=session)
                self.assertEqual(client.reads,([0,30] if fail else [0]) if enabled else [])
                self.assertEqual(session.view.telemetry()["runtime_profile"] is not None,enabled)

if __name__=="__main__":
    unittest.main()
