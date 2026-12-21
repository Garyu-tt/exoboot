"""Offline x86-64 BusyBox test. All input rows are synthetic."""
from pathlib import Path
import hashlib
import json
import os
import sys
import unittest

HERE = Path(__file__).resolve().parent
OLD = HERE.parents[1] / "p1-stock-installed1280-preflight-20261220"
RULE = HERE / "stock_installed1216.awk"
REFERENCE = OLD / "stock_installed1280.awk"
OBS = HERE.parent / "observed"
PINS = {
    OLD / "test_installed_gate.py": "7e686adb452cc211e7e5d2d5dd845854e6d3231cd4951433ac4fc84cd73d62b2",
    OLD / "stock_preflight.py": "7b9bc43a8c40c01b7bb2bef74f58ee667d1d15881e62f592738d98c6de66001f",
    REFERENCE: "d2f596383609af087c41603427187031817efb274aab4c020a2a1185a0592d78",
    RULE: "89f5e6456cf9878dac2a42b3a9c39623ee8e7b73eb4224393737e66c2453ad4d",
    OBS / "report.json": "12eb36d68a035ede695f2fc3898e285841a5a61401435121ee267754846b24b1",
    OBS / "cpus.json": "a8d31ee397fbb3f03f45911ddc7dc806f42fb035adda5b1bc8691133fce69ed0",
}
MIB = 1 << 20


def rounded(length):
    return (length + 4095) // 4096 * 4096


def floor(phase):
    # Derive from the original three input sizes, with every reserve retained.
    startup = 15128968 + 38792704 + 66692624 + (128 + 24) * MIB + 13603432
    steady = (24 + 256) * MIB
    other = (1216 + 8 + 128 + 8 + 16 + 16 + 128) * MIB
    return (other + max(startup, steady)) // 1024 + {"prestage": 32768, "poststage": 0}[phase]


class Capacity(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        for path, digest in PINS.items():
            if path.is_symlink() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError("unexpected source " + path.name)
        if not all(os.environ.get(k) for k in ("G06_BUSYBOX", "G06_MUSL")):
            raise RuntimeError("supply the pinned BusyBox and musl loader")
        sys.path.insert(0, str(OLD))
        try:
            import test_installed_gate as base
            if Path(base.__file__).resolve() != OLD / "test_installed_gate.py":
                raise ValueError("wrong fixture")
            base.InstalledGate.setUpClass()
            cls.base = base
        finally:
            sys.path.pop(0)
        obs = json.loads((OBS / "report.json").read_bytes())
        cls.elf = obs["runtime"]["binary_bytes"]
        cls.charge = 4 * MIB + rounded(cls.elf)

    def options(self, data, phase="poststage"):
        return dict(self.base.settings(data, phase), guest_mib=1216,
                    transfer_allocation_bytes=self.charge if phase == "prestage" else 0)

    def evaluate(self, data, rc, options=None, rule=RULE):
        args = ["awk"]
        for key, value in (self.options(data) if options is None else options).items():
            args.extend(["-v", f"{key}={value}"])
        p = self.base.exec_bb([*args, "-f", rule], data)
        self.assertEqual(p.stderr, b"")
        self.assertEqual(p.returncode, rc, p.stdout)
        self.assertEqual(p.stdout.count(b"\n"), 1)
        self.assertTrue(p.stdout.endswith(b"\n"))
        fields = p.stdout[:-1].decode("ascii").split(" ")
        self.assertEqual(fields[0], rule.stem + "_v1")
        result = dict(pair.split("=") for pair in fields[1:])
        self.assertEqual(len(result), len(fields) - 1)
        self.assertEqual(result["status"], {0: "fits", 2: "invalid", 3: "refused"}[rc])
        self.assertEqual(result["launch_authorized"], "0")
        if rc == 2:
            self.assertEqual(set(result), {"launch_authorized", "status", "reason"})
        return result

    def test_only_layout_changes(self):
        derived = REFERENCE.read_bytes().replace(b"BUSYBOX.md", b"README.md")
        derived = derived.replace(b"installed1280_v1", b"installed1216_v1").replace(b'"1280"', b'"1216"')
        derived = derived.replace(b"1941504", b"1875968").replace(b"1908736", b"1843200")
        self.assertEqual(derived, RULE.read_bytes())
        self.assertEqual(self.elf, 668504)
        self.assertEqual(self.charge, 4866048)
        self.assertEqual((floor("prestage"), floor("poststage")), (1875968, 1843200))

    def test_ledger(self):
        for phase in ("prestage", "poststage"):
            f = floor(phase)
            for free in (0, f - 4, f, f + 4, 1925848, f + 65532, f + 65536):
                for cma in (0, 515072):
                    data = self.base.fixture(free, cma)
                    args = self.options(data, phase)
                    with self.subTest(free=free, cma=cma, phase=phase):
                        out = self.evaluate(data, 0 if free >= f else 3, args)
                        old = self.evaluate(data, 0 if free >= f + 65536 else 3,
                                            self.base.settings(data, phase), REFERENCE)
                        self.assertEqual(int(old["margin_kib"]) + 65536, free - f)
                        self.assertEqual(int(out["margin_kib"]), free - f)
                        self.assertEqual(int(out["general_free_kib"]), free)
                        self.assertEqual(int(out["required_kib"]), f)
                        self.assertEqual(int(out["transfer_kib"]), f - floor("poststage"))
                        self.assertEqual(int(out["transfer_allocation_bytes"]), args["transfer_allocation_bytes"])

    def test_exclusive_layout_and_required_values(self):
        data = self.base.fixture(2100000)
        args = self.options(data)
        self.evaluate(data, 2, self.base.settings(data))
        self.evaluate(data, 2, args, REFERENCE)
        for key in args:
            self.evaluate(data, 2, {k: v for k, v in args.items() if k != key})
        for key in self.base.POLICY:
            for bad in (args[key] - 1, args[key] + 1, "0" + str(args[key]), str(args[key]) + ".0"):
                self.evaluate(data, 2, dict(args, **{key: bad}))
        for cow in (80, 96, 112):
            self.evaluate(data, 2, dict(args, cow_cap_mib=cow))
        self.evaluate(data, 2, dict(args, phase="launch"))

    def test_capacity_includes_the_whole_reserve(self):
        data = self.base.fixture(floor("prestage"))
        args = self.options(data, "prestage")
        for size in (0, 4194304, 4198401, 33554433, 33558528):
            self.evaluate(data, 2, dict(args, transfer_allocation_bytes=size))
        for size in (4198400, self.charge, 33554432):
            out = self.evaluate(data, 0, dict(args, transfer_allocation_bytes=size))
            self.assertEqual(out["margin_kib"], "0")
            self.evaluate(data, 2, dict(self.options(data), transfer_allocation_bytes=size))

    def test_malformed_and_swap(self):
        data = self.base.fixture(floor("poststage"))
        for bad in (data[:-1], data + data, data + b"\x00", data.replace(b"\n", b"\x00", 1),
                    data + b"mEmFree: 1 kB\n", data.replace(b" kB\n", b" kB\r\n"),
                    data.replace(b"CmaFree: 515072", b"CmaFree: 515076")):
            self.evaluate(bad, 2)
        for key in (b"SwapTotal", b"SwapFree", b"SwapCached"):
            self.evaluate(data.replace(key + b": 0", key + b": 4"), 2)
        self.evaluate(data, 2, dict(self.options(data), snapshot_bytes=len(data) + 1))


if __name__ == "__main__":
    unittest.main()
