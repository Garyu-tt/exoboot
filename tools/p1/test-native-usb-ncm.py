#!/usr/bin/env python3
"""Offline configfs transaction fixture and real detached-shell controls.

This does not mount configfs, load a module, open a USB device, configure a
network interface or claim kernel/Windows behavior. The applet shim models only
the documented create/link/bind/remove contract under a fresh ordinary /tmp
directory. The guard shell, timeout, setsid, file comparisons, nonces and signals
are executed. Every modeled configfs mutation is recorded and path-checked.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import pty
import shutil
import signal
import subprocess
import tarfile
import tempfile
import time
import uuid

SHIM = r'''#!/usr/bin/env python3
import json, os, pathlib, shutil, subprocess, sys, time
r=pathlib.Path(os.environ["P1_NCM_TEST_ROOT"])
g=r/"sys/kernel/config/usb_gadget/exoboot-p0"
f=g/"functions/ncm.p1"; link=g/"configs/c.2/ncm.p1"
u=r/"sys/class/udc/700d0000.xudc/state"; net=r/"sys/class/net/usb0"
a=sys.argv[1:]
def setting(name):
    p=r/name
    return p.read_text().strip() if p.exists() else ""
def log(op,path,value=None):
    p=pathlib.Path(path)
    assert str(p).startswith(str(g)+"/"), ("nonfixture mutation",path)
    with (r/"mutations.jsonl").open("a") as s:
        s.write(json.dumps(dict(op=op,path=str(p.relative_to(g)),value=value,time=time.monotonic()))+"\n")
def put(path,data):
    path.parent.mkdir(parents=True,exist_ok=True); path.write_text(data)
if a[:2]==["sh","-c"] and len(a)==6 and a[3]=="ncm-write":
    path=pathlib.Path(a[4]); val=a[5]
    assert path in (g/"UDC",f/"dev_addr",f/"host_addr")
    log("write",path,val)
    if path==g/"UDC" and not val and setting("hang-unbind"):
        (r/"hang-unbind").unlink(); time.sleep(8)
    if path==g/"UDC" and not val and setting("pause-rollback-unbind"):
        # A real signal arrives while the cleanup shell waits for this child.
        # Do not delay the initial apply; tests arm this after re-enumeration.
        path.write_text("\n")
        (r/"rollback-unbind-entered").write_text("yes")
        time.sleep(1)
    if path==g/"UDC" and val:
        assert val=="700d0000.xudc"
        assert (g/"configs/c.2/acm.GS0").is_symlink()
        if (link.is_symlink() and setting("fail-ncm-bind")) or setting("fail-any-bind"):
            sys.exit(5)
        if link.is_symlink():
            assert link.resolve()==f
            for name,data in {"address":(f/"dev_addr").read_text(),"ifindex":"10\n","operstate":"down\n","carrier":"0\n","flags":"0x1002\n","statistics/rx_packets":"0\n","statistics/tx_packets":"0\n"}.items():
                put(net/name,data)
            if setting("replace-ncm-link-on-bind"):
                previous=link.readlink(); link.rename(r/"retired-ncm-link")
                link.symlink_to(g/"functions/acm.GS0" if setting("wrong-ncm-target") else previous)
        u.write_text("configured\n" if not setting("no-host") else "not attached\n")
    elif path==g/"UDC": u.write_text("not attached\n")
    if path==f/"host_addr" and setting("fail-mac"): sys.exit(5)
    if not path.is_file(): sys.exit(6)
    path.write_text(val+"\n"); sys.exit(0)
if a[0]=="mkdir" and a[1:]==[str(f)]:
    log("mkdir",f)
    assert (g/"UDC").read_text()=="\n"
    if setting("missing-ncm-capability"): sys.exit(7)
    f.mkdir()
    for name,data in {"dev_addr":"02:00:00:00:00:01\n","host_addr":"02:00:00:00:00:02\n","qmult":"5","ifname":"usb0\n"}.items(): put(f/name,data)
    sys.exit(0)
if a[0]=="ln" and a[1:]==["-s",str(f),str(link)]:
    log("link",link,str(f)); assert (g/"UDC").read_text()=="\n"
    # Linux 4.9 configfs_get_target_path synthesizes this relative spelling,
    # even when ln was given an absolute target.
    target="../../../../usb_gadget/exoboot-p0/functions/ncm.p1" if setting("normalized-link") else str(f)
    link.symlink_to(target)
    if setting("pause-after-link-create"):
        (r/"link-created-before-record").write_text("yes")
        time.sleep(1)
    sys.exit(0)
if a[0]=="stat" and a[1:]==["-c","%d:%i",str(link)] and setting("fail-link-record"):
    sys.exit(9)
if a[0]=="rm" and a[1:]==[str(link)]:
    log("unlink",link); assert (g/"UDC").read_text()=="\n"
    link.unlink(); sys.exit(0)
if a[0]=="rmdir" and a[1:]==[str(f)]:
    log("rmdir",f); assert (g/"UDC").read_text()=="\n" and not link.is_symlink()
    assert set(p.name for p in f.iterdir())=={"dev_addr","host_addr","qmult","ifname"}
    for p in f.iterdir(): p.unlink()
    f.rmdir()
    if net.exists(): shutil.rmtree(net)
    sys.exit(0)
if a[0]=="sleep" and a[1:]==["1"] and setting("mutate-before-unbind"):
    (r/"run/p0/sample-30/raw-status").unlink()
if a[0]=="sleep" and a[1:]==["1"] and setting("tamper-before-unbind"):
    (g/"bcdDevice").write_text("0x0003\n")
if a[0]=="setsid" and "_recover" in a and setting("replace-link-before-recovery-worker"):
    target=link.readlink(); link.rename(r/"retired-ncm-link"); link.symlink_to(target)
if a[0] in ("mkdir","rmdir","rm","ln"):
    for x in a[1:]:
        if x.startswith(str(g)): raise RuntimeError(("unexpected configfs op",a))
os.execvp(a[0],a)
'''

MULTIPLEXER = r'''#!/bin/sh
case "$1" in
    mkdir|rmdir|rm|ln|setsid) exec python3 "$P1_NCM_TEST_ROOT/bin/configfs-op.py" "$@";;
    stat) if [ -f "$P1_NCM_TEST_ROOT/fail-link-record" ]; then
            exec python3 "$P1_NCM_TEST_ROOT/bin/configfs-op.py" "$@"
        fi;;
    sh) if [ "$2" = -c ] && [ "$4" = ncm-write ]; then
            exec python3 "$P1_NCM_TEST_ROOT/bin/configfs-op.py" "$@"
        fi;;
    sleep) if [ "$2" = 1 ]; then exec python3 "$P1_NCM_TEST_ROOT/bin/configfs-op.py" "$@"; fi;;
esac
exec "$@"
'''

BOOT = "6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6"
DEV = "02:5e:1d:11:00:02"
HOST = "02:5e:1d:11:00:01"
LEGACY_SHA = "c92702945feedde7967b80dd49d3fa28c97e716848afe980689df0b71ac49a36"
NORMALIZED_LINK = "../../../../usb_gadget/exoboot-p0/functions/ncm.p1"


class Fixture:
    def __init__(self, script, name, output):
        self.r = Path(tempfile.mkdtemp(prefix="exoboot-usb-ncm-test."))
        self.script = script
        self.name, self.output = name, output
        self.g = self.r / "sys/kernel/config/usb_gadget/exoboot-p0"
        self.d = self.r / ("run/p0/usb-ncm-" + uuid.uuid4().hex)
        self.s = self.r / "run/p0/sample-30"
        self.env = dict(os.environ, P1_NCM_TEST_ROOT=str(self.r))
        self.commands = []
        self.master, self.slave = pty.openpty()
        self.write(".fixture", "exoboot-usb-ncm-offline-v1\n")
        self.write("normalized-link", "yes")
        self.write("bin/configfs-op.py", SHIM)
        self.write("bin/busybox", MULTIPLEXER)
        (self.r / "bin/busybox").chmod(0o700)
        self.write("proc/sys/kernel/random/boot_id", BOOT + "\n")
        self.write("proc/sys/kernel/random/uuid", str(uuid.uuid4()) + "\n")
        self.write("proc/device-tree/serial-number", "NXV-2889FE3E-2FFA0E\0")
        self.write("proc/mounts", "rootfs / rootfs rw 0 0\nconfigfs /sys/kernel/config configfs rw 0 0\n")
        (self.r / "proc/uptime").symlink_to("/proc/uptime")
        udc = self.r / "sys/class/udc/700d0000.xudc"
        real_udc = self.r / "sys/devices/700d0000.xudc/udc/700d0000.xudc"
        real_udc.mkdir(parents=True)
        udc.parent.mkdir(parents=True)
        udc.symlink_to(real_udc)
        self.write("sys/class/udc/700d0000.xudc/state", "configured\n")
        (self.r / "sys/class/net").mkdir(parents=True)
        (self.r / "dev").mkdir()
        (self.r / "dev/ttyGS0").symlink_to(os.ttyname(self.slave))
        # An actual terminated child supplies the historical process identity.
        owner = subprocess.Popen(["sleep", "0.02"])
        self.pid = owner.pid
        original_stat = Path(f"/proc/{owner.pid}/stat").read_bytes()
        self.start = original_stat.decode().rsplit(") ", 1)[1].split()[19]
        self.owner_stat = self.r / "run/p0/original-s30-process.stat"
        self.owner_stat.parent.mkdir(parents=True)
        self.owner_stat.write_bytes(original_stat)
        self.owner_stat_sha = hashlib.sha256(original_stat).hexdigest()
        owner.wait(timeout=2)
        self.write("run/p0/sample-30/runner-pid", str(self.pid) + "\n")
        self.write("run/p0/sample-30/host-boot-id", BOOT + "\n")
        self.write("run/p0/sample-30/raw-status", "0\n")
        self.write("run/p0/sample-30/argv.nul", "/private/ld-linux\0--library-path\0/private/lib\0/private/runner\0--serial-stdin\0")
        attributes = {
            "UDC": "700d0000.xudc\n", "idVendor": "0x0955\n", "idProduct": "0x7020\n",
            "bcdDevice": "0x0002\n", "bcdUSB": "0x0200\n", "bMaxPacketSize0": "0x40\n",
            "bDeviceClass": "0xef\n", "bDeviceSubClass": "0x02\n", "bDeviceProtocol": "0x01\n",
            "os_desc/use": "0\n", "os_desc/qw_sign": "\n", "os_desc/b_vendor_code": "0x00\n",
            "configs/c.2/MaxPower": "2\n", "configs/c.2/bmAttributes": "0x80\n",
            "configs/c.2/strings/0x409/configuration": "ACM\n",
            "strings/0x409/manufacturer": "Exoboot\n", "strings/0x409/product": "Exoboot P0 RAM host\n",
            "strings/0x409/serialnumber": "NXV-2889FE3E-2FFA0E\n", "functions/acm.GS0/port_num": "0\n",
        }
        for path, data in attributes.items():
            target = self.g / path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(data)
        (self.g / "configs/c.2/acm.GS0").symlink_to(self.g / "functions/acm.GS0")
        self.original = self.tree()

    def write(self, path, data):
        p = self.r / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(data)

    def run(self, *args, tty=False):
        argv = ["/bin/sh", str(self.script), *map(str, args)]
        t = time.monotonic()
        cp = subprocess.run(argv, env=self.env, stdin=self.slave if tty else subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=12)
        self.commands.append(dict(argv=argv, code=cp.returncode, elapsed=time.monotonic()-t,
                                  stdout=cp.stdout.decode(), stderr=cp.stderr.decode(), tty=tty))
        return cp

    def capture(self):
        cp = self.run("capture", self.d, BOOT, self.pid, self.start, self.owner_stat, self.owner_stat_sha)
        assert cp.returncode == 0, self.commands[-1]
        digest = hashlib.sha256((self.d / "snapshot.manifest").read_bytes()).hexdigest()
        assert cp.stdout == f"snapshot_sha256={digest}\n".encode()
        self.digest = digest

    def start_guard(self, ttl=7):
        cp = self.run("start", self.d, self.digest, DEV, HOST, ttl)
        assert cp.returncode == 0, self.commands[-1]

    def failed_legacy(self):
        # Reproduce the actual failure with exact previously committed bytes,
        # not a handwritten approximation of its state or seal.
        archive = Path(__file__).resolve().parents[2] / "docs/evidence/p1-native-usb-ncm-configfs-20261218/offline-controls.tar.gz"
        with tarfile.open(archive, "r:gz") as tf:
            member = next(m for m in tf if m.name.endswith("/guard.sh"))
            legacy = tf.extractfile(member).read()
        assert hashlib.sha256(legacy).hexdigest() == LEGACY_SHA
        old_script = self.r / "legacy-guard.sh"
        old_script.write_bytes(legacy)
        current_script, self.script = self.script, old_script
        try:
            self.capture(); self.start_guard(7)
            assert self.wait({"rollback-failed", "rolled-back"}) == "rollback-failed"
        finally:
            self.script = current_script
        end = time.monotonic() + 4
        pid = int((self.d / "worker.pid").read_text())
        while not (self.d / "worker.end.uptime").exists() or Path(f"/proc/{pid}").exists():
            assert time.monotonic() < end, ("legacy worker not yet absent", pid)
            time.sleep(.02)
        link = self.g / "configs/c.2/ncm.p1"
        self.observed_inode = f"{link.lstat().st_dev}:{link.lstat().st_ino}"
        self.observed_target = str(link.readlink())
        assert self.observed_target == NORMALIZED_LINK
        assert (self.d / "worker.result-reason").read_text() == "apply-failed\n"
        assert not (self.d / "challenge").exists()
        self.sealed_before = {name: (self.d / name).read_bytes() for name in
                              ["guard.sh", "snapshot.manifest", "gadget.before.tsv", "owner.boot", "owner.pid", "owner.start", "owner.stat", "captured.uptime", "before.udc", "sample-status.sha", "sample-argv.sha"]}

    def recover(self, mode="recover-failed", digest=None):
        return self.run(mode, self.d, self.digest if digest is None else digest,
                        self.observed_inode, self.observed_target)

    def wait_recovery(self):
        p = self.d / "recovery-v1/result"
        end = time.monotonic() + 12
        while not p.exists():
            assert time.monotonic() < end, (self.d / "recovery-v1/worker.log").read_text()
            time.sleep(.02)
        return p.read_text().strip()

    def wait(self, states, timeout=15):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            p = self.d / "state"
            state = p.read_text().strip() if p.exists() else ""
            if state in states:
                return state
            time.sleep(.03)
        logs = {p.name: p.read_text(errors="replace") for p in self.d.glob("*.log")}
        raise AssertionError((self.name, "state timeout", states, logs))

    def mutation_log(self):
        p = self.r / "mutations.jsonl"
        return [json.loads(x) for x in p.read_text().splitlines()] if p.exists() else []

    def tree(self):
        data = {}
        for p in sorted(self.g.rglob("*")):
            info = p.lstat()
            value = ["link", str(p.readlink())] if p.is_symlink() else ["dir"] if p.is_dir() else ["file", p.read_bytes().hex()]
            data[str(p.relative_to(self.g))] = [info.st_dev, info.st_ino, *value]
        return data

    def restored(self, expected=None):
        assert self.tree() == (self.original if expected is None else expected), (self.name, "original config or identity changed")
        assert not (self.r / "run/p0/usb-ncm-active").exists()
        for mutation in self.mutation_log():
            assert mutation["path"] in {"UDC", "functions/ncm.p1", "functions/ncm.p1/dev_addr", "functions/ncm.p1/host_addr", "configs/c.2/ncm.p1"}, mutation

    def finish(self):
        # Let each owned shell finish its bounded cleanup before snapshotting.
        for name in ["worker", "restore", "recovery-v1/worker"]:
            pidfile = self.d / (name + ".pid")
            old = self.d / (name + ".stat")
            if not pidfile.exists() or not old.exists(): continue
            pid = int(pidfile.read_text())
            end = time.monotonic() + 2
            while time.monotonic() < end:
                stat = Path(f"/proc/{pid}/stat")
                if not stat.exists() or stat.read_text().rsplit(") ", 1)[1].split()[0] == "Z": break
                time.sleep(.03)
        # Preserve exact raw shell evidence, including intentionally failing cases.
        target = self.output / self.name
        target.mkdir()
        if self.d.exists(): shutil.copytree(self.d, target / "attempt", symlinks=True)
        (target / "commands.json").write_text(json.dumps(self.commands, indent=2) + "\n")
        (target / "mutations.json").write_text(json.dumps(self.mutation_log(), indent=2) + "\n")
        (target / "fixture.json").write_text(json.dumps(dict(root=str(self.r), name=self.name, original=self.original), indent=2) + "\n")
        pidfile = self.d / "worker.pid"
        if pidfile.exists():
            pid = int(pidfile.read_text())
            # Only this fixture's exact process, if still alive, can be signaled.
            stat = Path(f"/proc/{pid}/stat")
            old = self.d / "worker.stat"
            if stat.exists() and old.exists():
                current = stat.read_text().rsplit(") ", 1)[1].split()
                previous = old.read_text().rsplit(") ", 1)[1].split()
                if current[19] == previous[19] and current[0] != "Z":
                    os.kill(pid, signal.SIGTERM)
                    time.sleep(.2)
        os.close(self.master); os.close(self.slave)
        shutil.rmtree(self.r)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--script", type=Path, default=Path(__file__).with_name("native-usb-ncm.sh"))
    ap.add_argument("--case", action="append", default=[], dest="selected_cases",
                    help="run one named control; may be repeated")
    args = ap.parse_args()
    args.output.mkdir(parents=True)
    results = []
    known_cases = set()

    def case(name, test):
        known_cases.add(name)
        if args.selected_cases and name not in args.selected_cases:
            return
        fixture = Fixture(args.script.resolve(), name, args.output)
        try:
            test(fixture)
            results.append(dict(name=name, passed=True))
            print("PASS", name, flush=True)
        finally:
            fixture.finish()

    def capture_refusal(f, change, reason):
        change(f)
        cp = f.run("capture", f.d, BOOT, f.pid, f.start, f.owner_stat, f.owner_stat_sha)
        assert cp.returncode != 0
        assert reason.encode() in cp.stderr, f.commands[-1]
        assert not f.mutation_log()

    case("missing-s30-raw-status", lambda f: capture_refusal(f, lambda x: (x.s / "raw-status").unlink(), "sample_not_quiescent"))
    case("live-s30-despite-status", lambda f: capture_refusal(f, lambda x: (x.r / f"proc/{x.pid}").mkdir(), "sample_not_quiescent"))
    case("wrong-host-boot", lambda f: capture_refusal(f, lambda x: x.write("proc/sys/kernel/random/boot_id", str(uuid.uuid4()) + "\n"), "sample_not_quiescent"))
    case("extra-function", lambda f: capture_refusal(f, lambda x: (x.g / "functions/ecm.unowned").mkdir(), "unexpected_gadget_layout"))
    case("changed-acm-target", lambda f: capture_refusal(f, lambda x: ((x.g / "configs/c.2/acm.GS0").unlink(), (x.g / "configs/c.2/acm.GS0").symlink_to(x.g / "functions/missing")), "unexpected_gadget_layout"))

    def wrong_start(f):
        cp = f.run("capture", f.d, BOOT, f.pid, int(f.start) + 1, f.owner_stat, f.owner_stat_sha)
        assert cp.returncode != 0 and b"bad_owner_identity" in cp.stderr
        assert not f.mutation_log()
    case("historical-starttime-mismatch", wrong_start)

    def escaped_namespace(f):
        (f.r / "proc").rename(f.r / "original-proc")
        (f.r / "proc").symlink_to("/proc")
        cp = f.run("capture", f.d, BOOT, f.pid, f.start, f.owner_stat, f.owner_stat_sha)
        assert cp.returncode != 0 and b"ram_or_configfs_check" in cp.stderr
        assert not f.mutation_log()
    case("fixture-namespace-escape-denied", escaped_namespace)

    def changed_descriptor(f):
        f.capture()
        (f.g / "bcdDevice").write_text("0x0003\n")
        assert f.run("start", f.d, f.digest, DEV, HOST, 4).returncode != 0
        assert not f.mutation_log()
    case("descriptor-recheck", changed_descriptor)

    def churn_attributes(f, generation):
        before = f.tree()
        retired = f.r / f"retired-attributes-{generation}"
        names = [name for name, row in f.original.items()
                 if row[2] == "file" and name != "UDC"]
        assert len(names) == 18
        for name in names:
            path = f.g / name
            data = path.read_bytes()
            old = retired / name
            old.parent.mkdir(parents=True, exist_ok=True)
            # Keep the old inode allocated, so replacement cannot reuse it.
            path.rename(old)
            path.write_bytes(data)
        after = f.tree()
        for name, row in before.items():
            if name in names:
                assert after[name][0] == row[0] and after[name][1] != row[1]
                assert after[name][2:] == row[2:]
            else:
                assert after[name] == row

    def attribute_inode_churn(f):
        f.capture()
        churn_attributes(f, "before-start")
        f.start_guard(12)
        f.wait({"waiting-for-host"})
        churn_attributes(f, "before-rollback")
        current = f.tree()
        expected = {name: current[name] for name in f.original}
        os.kill(int((f.d / "worker.pid").read_text()), signal.SIGTERM)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rolled-back"
        f.restored(expected)
    case("attribute-inode-churn-start-and-rollback", attribute_inode_churn)

    def replace_owned_identity(f, kind):
        if kind == "directory":
            path = f.g / "functions/acm.GS0"
            old = f.r / "retired-acm"
            path.rename(old)
            path.mkdir()
            (path / "port_num").write_bytes((old / "port_num").read_bytes())
        else:
            path = f.g / "configs/c.2/acm.GS0"
            target = path.readlink()
            path.rename(f.r / "retired-acm-link")
            path.symlink_to(target)
        assert path.lstat().st_ino != f.original[str(path.relative_to(f.g))][1]

    for kind in ("directory", "link"):
        def replaced_before_start(f, kind=kind):
            f.capture()
            replace_owned_identity(f, kind)
            before = f.tree()
            cp = f.run("start", f.d, f.digest, DEV, HOST, 4)
            assert cp.returncode != 0 and b"changed_snapshot_or_sample" in cp.stderr
            assert not f.mutation_log() and f.tree() == before
        case(f"replaced-acm-{kind}-before-start", replaced_before_start)

        def replaced_before_restore(f, kind=kind):
            f.capture(); f.start_guard(12); f.wait({"waiting-for-host"})
            replace_owned_identity(f, kind)
            before, mutations = f.tree(), f.mutation_log()
            os.kill(int((f.d / "worker.pid").read_text()), signal.SIGTERM)
            assert f.wait({"rolled-back", "rollback-failed"}) == "rollback-failed"
            assert f.tree() == before and f.mutation_log() == mutations
            assert (f.g / "UDC").read_text() == "700d0000.xudc\n"
            assert (f.r / "run/p0/usb-ncm-active").is_dir()
        case(f"replaced-acm-{kind}-before-rollback", replaced_before_restore)

    def attribute_symlink(f):
        f.capture()
        path = f.g / "bcdDevice"
        old = f.r / "retired-attribute"
        path.rename(old)
        path.symlink_to(old)
        assert path.read_bytes() == old.read_bytes()
        cp = f.run("start", f.d, f.digest, DEV, HOST, 4)
        assert cp.returncode != 0 and b"changed_snapshot_or_sample" in cp.stderr
        assert not f.mutation_log()
    case("attribute-symlink-refused", attribute_symlink)

    def invalid_requests(f):
        f.capture()
        for digest, dev, host, ttl in [("0"*64, DEV, HOST, 4), (f.digest, "03:00:00:00:00:01", HOST, 4), (f.digest, DEV, DEV, 4), (f.digest, DEV, HOST, "999999999999999999999")]:
            assert f.run("start", f.d, digest, dev, host, ttl).returncode != 0
        assert not f.mutation_log()
    case("invalid-start-parameters", invalid_requests)

    def timeout_rollback(f):
        f.capture(); f.start_guard(5)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rolled-back"
        f.restored()
    case("timeout-exact-restore", timeout_rollback)

    def prewrite(f):
        f.capture(); f.write("mutate-before-unbind", "yes")
        f.start_guard(5)
        assert f.wait({"refused-before-mutation"}) == "refused-before-mutation"
        assert not f.mutation_log()
    case("child-critical-revalidation", prewrite)

    for name, setting in [("ncm-capability-failure", "missing-ncm-capability"), ("ncm-bind-failure", "fail-ncm-bind"), ("ncm-mac-failure", "fail-mac")]:
        def failed_apply(f, setting=setting):
            f.capture(); f.write(setting, "yes"); f.start_guard(7)
            assert f.wait({"rolled-back", "rollback-failed"}) == "rolled-back"
            f.restored()
        case(name, failed_apply)

    def hup(f):
        f.capture(); f.start_guard(6); f.wait({"waiting-for-host"})
        pid = int((f.d / "worker.pid").read_text())
        os.kill(pid, signal.SIGHUP)
        time.sleep(.1)
        assert Path(f"/proc/{pid}/stat").exists()
        assert f.wait({"rolled-back", "rollback-failed"}) == "rolled-back"
        f.restored()
    case("detached-hup-survival", hup)

    def term(f):
        f.capture(); f.start_guard(7); f.wait({"waiting-for-host"})
        os.kill(int((f.d / "worker.pid").read_text()), signal.SIGTERM)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rolled-back"
        f.restored()
    case("term-cleanup", term)

    def repeated_term(f):
        f.capture(); f.start_guard(12); f.wait({"waiting-for-host"})
        f.write("pause-rollback-unbind", "yes")
        pid = int((f.d / "worker.pid").read_text())
        os.kill(pid, signal.SIGTERM)
        end = time.monotonic() + 4
        while not (f.r / "rollback-unbind-entered").exists():
            assert time.monotonic() < end
            time.sleep(.02)
        os.kill(pid, signal.SIGTERM)
        assert f.wait({"rolled-back", "rollback-failed"}, 5) == "rolled-back"
        f.restored()
    case("repeated-term-during-rollback", repeated_term)

    def term_before_link_record(f):
        f.capture(); f.write("pause-after-link-create", "yes"); f.start_guard(7)
        end = time.monotonic() + 5
        while not (f.r / "link-created-before-record").exists():
            assert time.monotonic() < end
            time.sleep(.02)
        assert not (f.d / "link.inode").exists()
        pid = int((f.d / "worker.pid").read_text())
        os.kill(pid, signal.SIGTERM); time.sleep(.05); os.kill(pid, signal.SIGTERM)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rolled-back"
        f.restored()
        assert (f.d / "link.target").read_text() == NORMALIZED_LINK + "\n"
    case("term-between-link-create-and-identity-record", term_before_link_record)

    def link_record_failure(f):
        f.capture(); f.write("fail-link-record", "yes"); f.start_guard(7)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rollback-failed"
        # A failed identity read must not invent ownership to delete the link.
        assert (f.g / "configs/c.2/ncm.p1").is_symlink()
        assert (f.g / "configs/c.2/acm.GS0").is_symlink()
        assert (f.g / "UDC").read_text() == "\n"
        assert (f.r / "run/p0/usb-ncm-active").is_dir()
        assert not any(m["op"] in {"unlink", "rmdir"} for m in f.mutation_log())
    case("link-identity-io-failure-keeps-ownership-lock", link_record_failure)

    def changed_before_rollback(f):
        f.capture(); f.start_guard(12); f.wait({"waiting-for-host"})
        (f.g / "bcdDevice").write_text("0x0003\n")
        before = f.tree()
        mutations = f.mutation_log()
        os.kill(int((f.d / "worker.pid").read_text()), signal.SIGTERM)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rollback-failed"
        assert f.tree() == before, "rollback detached or changed an unowned gadget"
        assert f.mutation_log() == mutations
        assert (f.g / "UDC").read_text() == "700d0000.xudc\n"
        assert (f.r / "run/p0/usb-ncm-active").is_dir()
    case("changed-inventory-before-rollback", changed_before_rollback)

    def replaced_function(f):
        f.capture(); f.start_guard(12); f.wait({"waiting-for-host"})
        function = f.g / "functions/ncm.p1"
        # Simulate another owner removing the original object and replacing its
        # path. A dangling symlink must not evade the ownership check.
        function.rename(f.r / "retired-ncm")
        function.symlink_to(f.r / "absent-unowned-object")
        before = f.tree()
        mutations = f.mutation_log()
        os.kill(int((f.d / "worker.pid").read_text()), signal.SIGTERM)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rollback-failed"
        assert f.tree() == before, "rollback modified a replacement function"
        assert f.mutation_log() == mutations
        assert (f.g / "UDC").read_text() == "700d0000.xudc\n"
    case("replaced-function-before-rollback", replaced_function)

    for when in ("candidate", "rollback"):
        for wrong in (False, True):
            def changed_ncm_link(f, when=when, wrong=wrong):
                f.capture()
                if when == "candidate":
                    f.write("replace-ncm-link-on-bind", "yes")
                    if wrong: f.write("wrong-ncm-target", "yes")
                f.start_guard(12)
                if when == "rollback":
                    f.wait({"waiting-for-host"})
                    path = f.g / "configs/c.2/ncm.p1"
                    target = path.readlink()
                    path.rename(f.r / "retired-ncm-link")
                    path.symlink_to(f.g / "functions/acm.GS0" if wrong else target)
                    before, mutations = f.tree(), f.mutation_log()
                    os.kill(int((f.d / "worker.pid").read_text()), signal.SIGTERM)
                assert f.wait({"rollback-failed", "rolled-back"}) == "rollback-failed"
                writes = [m["value"] for m in f.mutation_log() if m["op"] == "write" and m["path"] == "UDC"]
                assert writes == ["", "700d0000.xudc"], writes
                if when == "rollback":
                    assert f.tree() == before and f.mutation_log() == mutations
                assert (f.g / "UDC").read_text() == "700d0000.xudc\n"
                assert (f.r / "run/p0/usb-ncm-active").is_dir()
            case(f"ncm-link-{'wrong-target' if wrong else 'same-target-replaced'}-before-{when}", changed_ncm_link)

    def confirm_restore(f):
        f.capture(); f.start_guard(12); f.wait({"waiting-for-host"})
        end = time.monotonic() + 3
        while not (f.d / "challenge").exists():
            assert time.monotonic() < end
            time.sleep(.02)
        nonce = (f.d / "challenge").read_text().strip()
        assert f.run("confirm", f.d, "0"*32, "a"*64, tty=True).returncode != 0
        assert f.run("confirm", f.d, nonce, "a"*64).returncode != 0
        assert f.run("confirm", f.d, nonce, "a"*64, tty=True).returncode == 0
        assert f.wait({"retained", "rollback-failed"}) == "retained"
        assert (f.g / "configs/c.2/acm.GS0").lstat().st_ino == f.original["configs/c.2/acm.GS0"][1]
        assert (f.g / "configs/c.2/ncm.p1").is_symlink()
        assert (f.d / "link.target").read_text() == NORMALIZED_LINK + "\n"
        link = f.g / "configs/c.2/ncm.p1"
        assert (f.d / "link.inode").read_text() == f"{link.lstat().st_dev}:{link.lstat().st_ino}\n"
        assert f.run("rollback", f.d, nonce).returncode == 0
        assert f.wait({"rolled-back", "rollback-failed", "restore-refused"}) == "rolled-back"
        f.restored()
    case("explicit-tty-confirm-and-later-restore", confirm_restore)

    def legacy_recovery(f):
        f.failed_legacy()
        before, mutations = f.tree(), f.mutation_log()
        assert f.recover("recover-check").returncode == 0, f.commands[-1]
        assert f.tree() == before and f.mutation_log() == mutations
        assert not (f.d / "recovery-v1").exists()
        assert f.recover().returncode == 0, f.commands[-1]
        assert f.wait_recovery() == "verified-acm-only"
        assert f.wait({"rolled-back"}) == "rolled-back"
        f.restored()
        assert {name: (f.d / name).read_bytes() for name in f.sealed_before} == f.sealed_before
        assert f.recover().returncode != 0
    case("legacy-normalized-link-sealed-recovery", legacy_recovery)

    def recovery_late_recheck(f):
        f.failed_legacy()
        mutations = f.mutation_log()
        f.write("replace-link-before-recovery-worker", "yes")
        assert f.recover().returncode == 0
        assert f.wait_recovery() == "refused-before-mutation"
        assert f.mutation_log() == mutations
        assert (f.g / "UDC").read_text() == "700d0000.xudc\n"
        assert (f.d / "state").read_text() == "rollback-failed\n"
        assert (f.r / "run/p0/usb-ncm-active").is_dir()
    case("legacy-recovery-child-rechecks-link-before-detach", recovery_late_recheck)

    def recovery_repeated_term(f):
        f.failed_legacy()
        f.write("pause-rollback-unbind", "yes")
        assert f.recover().returncode == 0
        end = time.monotonic() + 5
        while not (f.r / "rollback-unbind-entered").exists():
            assert time.monotonic() < end
            time.sleep(.02)
        pid = int((f.d / "recovery-v1/worker.pid").read_text())
        os.kill(pid, signal.SIGTERM); time.sleep(.05); os.kill(pid, signal.SIGTERM)
        assert f.wait_recovery() == "verified-acm-only"
        f.restored()
    case("legacy-recovery-repeated-term-during-rollback", recovery_repeated_term)

    def recovery_bind_failure(f):
        f.failed_legacy()
        f.write("fail-any-bind", "yes")
        assert f.recover().returncode == 0
        assert f.wait_recovery() == "rollback-failed"
        assert (f.d / "state").read_text() == "rollback-failed\n"
        assert (f.r / "run/p0/usb-ncm-active").is_dir()
        assert (f.g / "configs/c.2/acm.GS0").is_symlink()
        assert (f.g / "UDC").read_text() == "\n"
    case("legacy-recovery-failed-bind-keeps-lock", recovery_bind_failure)

    def legacy_refusal(f, reason):
        f.failed_legacy()
        live = None
        digest = None
        if reason == "wrong-seal": digest = "0" * 64
        elif reason == "live-worker":
            live = subprocess.Popen(["sleep", "10"])
            (f.d / "worker.pid").write_text(str(live.pid) + "\n")
            (f.d / "worker.stat").write_bytes(Path(f"/proc/{live.pid}/stat").read_bytes())
        elif reason == "live-guest":
            (f.r / f"proc/{f.pid}").mkdir()
        elif reason == "changed-original":
            (f.g / "bcdDevice").write_text("0x0003\n")
        elif reason == "changed-function":
            path = f.g / "functions/ncm.p1"
            path.rename(f.r / "retired-function")
            shutil.copytree(f.r / "retired-function", path)
        elif reason in {"changed-link", "wrong-link-target"}:
            path = f.g / "configs/c.2/ncm.p1"
            path.rename(f.r / "retired-ncm-link")
            path.symlink_to(f.g / "functions/acm.GS0" if reason == "wrong-link-target" else f.observed_target)
            if reason == "wrong-link-target":
                # Even a fresh operator observation cannot authorize a wrong
                # resolved target by merely supplying its matching identity.
                f.observed_inode = f"{path.lstat().st_dev}:{path.lstat().st_ino}"
                f.observed_target = str(path.readlink())
        elif reason == "changed-old-helper":
            (f.d / "guard.sh").write_bytes((f.d / "guard.sh").read_bytes() + b"\n")
        elif reason == "wrong-lock":
            (f.r / "run/p0/usb-ncm-active/owner").write_text("/run/p0/unowned\n")
        else: raise AssertionError(reason)
        before, mutations = f.tree(), f.mutation_log()
        try:
            cp = f.recover(digest=digest)
            assert cp.returncode != 0 and b"legacy_recovery_preflight" in cp.stderr, f.commands[-1]
            assert f.tree() == before and f.mutation_log() == mutations
            assert (f.g / "UDC").read_text() == "700d0000.xudc\n"
            assert (f.r / "run/p0/usb-ncm-active").is_dir()
            assert not (f.d / "recovery-v1").exists()
        finally:
            if live is not None:
                live.terminate(); live.wait(timeout=2)
    for reason in ["wrong-seal", "live-worker", "live-guest", "changed-original", "changed-function", "changed-link", "wrong-link-target", "changed-old-helper", "wrong-lock"]:
        case("legacy-recovery-refuses-" + reason, lambda f, reason=reason: legacy_refusal(f, reason))

    def bounded_write(f):
        f.capture(); f.write("hang-unbind", "yes"); f.start_guard(6)
        t = time.monotonic()
        assert f.wait({"rolled-back", "rollback-failed"}, 12) == "rolled-back"
        assert time.monotonic()-t < 10
        f.restored()
    case("bounded-configfs-write", bounded_write)

    def unrecoverable(f):
        f.capture(); f.write("fail-any-bind", "yes"); f.start_guard(6)
        assert f.wait({"rolled-back", "rollback-failed"}) == "rollback-failed"
        assert (f.g / "configs/c.2/acm.GS0").is_symlink()
        assert (f.r / "run/p0/usb-ncm-active").is_dir()
        assert (f.g / "UDC").read_text() == "\n"
        binds = [x for x in f.mutation_log() if x["op"] == "write" and x["path"] == "UDC" and x["value"]]
        assert len(binds) == 2, binds
    case("failed-restore-never-claims-success", unrecoverable)

    unknown_cases = set(args.selected_cases) - known_cases
    if unknown_cases:
        ap.error("unknown case(s): " + ", ".join(sorted(unknown_cases)))

    receipt = dict(schema="p1-usb-ncm-offline-v1", script_sha256=hashlib.sha256(args.script.read_bytes()).hexdigest(),
                   test_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(), cases=results,
                   selected_cases=args.selected_cases,
                   physical_usb_exercised=False, windows_binding_exercised=False, network_configuration_performed=False)
    (args.output / "result.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(f"PASS {len(results)} offline cases; no hardware/network operation", flush=True)


if __name__ == "__main__":
    main()
