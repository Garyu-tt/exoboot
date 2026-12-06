import importlib.util
import pathlib
import struct
import sys
import unittest

root = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("trace_decode", root / "tools/exoboot/trace_decode.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

def packet(records):
    return struct.pack("<4sIII", b"EXTR", 1, len(records), 24) + b"".join(
        struct.pack("<QQII", *r) for r in records
    )

class Tests(unittest.TestCase):
    def test_empty(self):
        self.assertEqual(mod.decode(packet([])), [])
    def test_records(self):
        self.assertEqual(mod.decode(packet([(9, 5, 1, 0), (10, 1, 7, 99)])),
            [{"seq":9,"tick":5,"stage":"start","status":0},
             {"seq":10,"tick":1,"stage":"recovery","status":99}])
    def test_reject(self):
        good = packet([(1, 0, 1, 0)])
        bad = [b"", good[:-1], good+b"x", b"BAD!"+good[4:],
               good[:4]+b"\x02"+good[5:], packet([(0,0,0,0)]),
               packet([(1,0,1,0),(3,0,1,0)]), packet([(0,0,1,0)]*65)]
        for data in bad:
            with self.subTest(data=data[:40]), self.assertRaises(ValueError):
                mod.decode(data)

if __name__ == "__main__":
    fixture = pathlib.Path(sys.argv.pop(1))
    data = mod.decode(fixture.read_bytes())
    assert len(data) == 64 and data[0]["seq"] == 16 and data[-1]["seq"] == 79
    assert data[-1]["tick"] == 790 and data[-1]["status"] == 79
    assert all(x["stage"] == "handoff" for x in data)
    unittest.main()
