#!/usr/bin/env python3
"""Validate the immutable S31 start export without contacting any device."""
import csv
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
import tarfile

HERE = Path(__file__).resolve().parent
SNAP = HERE / "snapshot"
digest = lambda data: hashlib.sha256(data).hexdigest()
archive_sha = "7c7edc7395f1a945277bfcf9082d7c895e01ad6aa1ebd5839e76f42a04ed962f"
archive = HERE / "raw/receiver/snapshot.tgz"
assert len(archive.read_bytes()) == 40138 and digest(archive.read_bytes()) == archive_sha
received = json.loads((HERE / "raw/receiver/received.json").read_bytes())
assert received["bytes"] == 40138 and received["sha256"] == archive_sha

raw_count = 0
for name in ["artifact-hashes.json", "capture-artifact-hashes.json"]:
    manifest = json.loads((HERE / name).read_bytes())
    for item in manifest["files"]:
        data = (HERE / "raw" / item["path"]).read_bytes()
        assert len(data) == item["bytes"] and digest(data) == item["sha256"]
        raw_count += 1
assert raw_count == 21

members = json.loads((HERE / "archive-members.json").read_bytes())
expected = {item["path"]: item for item in members}
assert len(members) == len(expected) == 35
seen = set()
with tarfile.open(archive, "r:gz") as tar:
    for member in tar.getmembers():
        path = PurePosixPath(member.name)
        assert not path.is_absolute() and ".." not in path.parts
        assert member.isfile() or member.isdir()
        if member.isdir():
            continue
        name = str(path)
        assert name not in seen and name in expected
        seen.add(name)
        data = tar.extractfile(member).read()
        assert data == (SNAP / name).read_bytes()
        assert len(data) == expected[name]["bytes"] == member.size
        assert digest(data) == expected[name]["sha256"]
assert seen == set(expected)

prefix = (HERE / "raw/serial11/received-prefix-38172.bin").read_bytes()
previous = (HERE.parent / "preflight-01/raw/serial11/received-prefix-28541.bin").read_bytes()
assert len(prefix) == 38172 and prefix[:len(previous)] == previous
uart = prefix.replace(b"\r", b"").decode()
commands = sorted((HERE / "raw/serial11/commands").glob("*.sent.json"))
assert len(commands) == 9
for path in commands:
    receipt = json.loads(path.read_bytes())
    command = path.with_name(path.name.replace(".sent.json", ".txt")).read_bytes()
    assert receipt["outcome"] == "sent-once"
    assert receipt["bytes"] == len(command) and receipt["sha256"] == digest(command)
for marker in ["__S31_LAUNCHER_DELIVERY__", "__S31_LAUNCH_REQUEST__", "__S31_START_ARCHIVE02__"]:
    assert re.findall(r"^" + marker + r" raw=(\d+)$", uart, re.M) == ["0"]
assert "tar: can't execute 'gzip': No such file or directory\n" in uart
assert re.search(r"^.*\s0 Dec 18 15:54 snapshot\.tgz$", uart, re.M)
assert f"\n{archive_sha}  /run/p0/p1-proshka-s31-01/start-export-02/snapshot.tgz\n40138\n" in uart

launcher = (SNAP / "launcher.sh").read_bytes()
launcher_sha = "a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420"
assert digest(launcher) == launcher_sha == (SNAP / "launcher.sha256").read_text().strip()
assert launcher_sha == json.loads((HERE.parent / "launcher-review/review.json").read_bytes())["source_sha256"]
runtime_manifest = (SNAP / "runtime-manifest.json").read_bytes()
assert digest(runtime_manifest) == "e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb"
runtime = json.loads(runtime_manifest)
assert runtime["skrillex_commit"] == "f393c2468a791dbaf3c8d740eebcc2539623e246"
assert runtime["skrillex_tree"] == "a3a37993b2203f63f440b75341591e6fed73adf5"
argv = (SNAP / "argv.nul").read_bytes()
assert argv.endswith(b"\0") and len(argv.split(b"\0")[:-1]) == 27
assert argv == (SNAP / "runner.cmdline").read_bytes()
assert argv.replace(b"\0", b"\n") == (SNAP / "argv.txt").read_bytes()
assert (SNAP / "argv.txt").read_bytes() == (HERE.parent / "launcher-review/author-controls/plan.stdout").read_bytes()
assert "/run/p0/p1-proshka-s31-01/runtime/bin/linux_direct16" in (SNAP / "runner.maps").read_text()
assert (SNAP / "host-boot-id").read_text().strip() == "6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6"

def proc_stat(path):
    text = path.read_text().strip()
    first, last = text.index("("), text.rindex(")")
    rest = text[last + 2:].split()
    return dict(pid=int(text[:first]), name=text[first + 1:last], state=rest[0],
                parent=int(rest[1]), group=int(rest[2]), session=int(rest[3]),
                tty=int(rest[4]), starttime=int(rest[19]))

supervisor = proc_stat(SNAP / "supervisor.stat")
initial = proc_stat(SNAP / "runner-start.stat")
live = proc_stat(SNAP / "runner-live.stat")
assert supervisor["pid"] == int((SNAP / "supervisor-pid").read_text()) == 14097
assert supervisor["session"] == supervisor["group"] == 14097 and supervisor["tty"] == 0
assert "0 -> /dev/null\n" in (SNAP / "supervisor.fds").read_text()
assert initial["pid"] == live["pid"] == int((SNAP / "runner-pid").read_text()) == 14550
assert initial["starttime"] == live["starttime"] == 6181371
assert live["state"] == "R" and live["parent"] == live["session"] == live["group"] == 14097
assert live["tty"] == 0

# Preserved reviewed source, byte-identical to the gate pinned by the target
# launcher. This copy is not represented as a separately device-exported file.
gate = HERE / "reviewed-gate.awk"
assert digest(gate.read_bytes()) == "c297e59ab24a1f58d439f27837ccaf947a7b6828dd6d698185d22d4d2dd1a449"
variables = dict(phase="poststage", base_bytes=682305938, base_resident_bytes=682307584,
                 guest_mib=1536, cow_cap_mib=256, backend_mib=8,
                 startup_runtime_bytes=252474029, steady_runtime_bytes=16777216,
                 gpu_shadow_mib=256, host_reserve_mib=128)
command = ["awk"]
for key, value in variables.items():
    command += ["-v", f"{key}={value}"]
command += ["-f", str(gate), str(SNAP / "final-admission/meminfo")]
repeat = subprocess.run(command, capture_output=True, check=True, timeout=10)
admission = json.loads((SNAP / "final-admission/memory.json").read_bytes())
assert json.loads(repeat.stdout) == admission
assert (SNAP / "final-admission/memory.status").read_bytes() == b"0\n"
assert admission["remaining_unreserved_bytes"] == 8552448
assert admission["base_additional_bytes"] == admission["cached_or_mem_available_credit_bytes"] == 0
before_mounts = (SNAP / "final-admission/mounts").read_text()
after_mounts = (SNAP / "cow-mounted.mounts").read_text()
assert "/run/p0/p1-proshka-s31-01/cow/tmpfs" not in before_mounts
assert "p1-s31-cow /run/p0/p1-proshka-s31-01/cow/tmpfs tmpfs rw,nosuid,nodev,noexec,relatime,size=262144k,mode=700 0 0\n" in after_mounts
assert "tmpfs /run/p0/p1-proshka-s31-01/base tmpfs ro,nosuid,nodev,noexec,relatime,size=720896k,mode=700 0 0\n" in before_mounts
cow = [int(value) for value in (SNAP / "cow.stat").read_text().split()]
assert cow[0] == 20 and cow[2] == 268382208 <= 256 * 1048576
assert cow[3] * 512 <= cow[2]

for line in (SNAP / "log-prefix-sizes.txt").read_text().splitlines():
    name, observed, copied = line.split()
    assert int(observed) == int(copied) == len((SNAP / (name + ".prefix")).read_bytes())
runner = (SNAP / "runner.log.prefix").read_text()
serial = (SNAP / "serial.log.prefix").read_text()
progress = re.findall(r"^progress retired=(\d+) calls=(\d+) rip=([0-9a-f]+)$", runner, re.M)
assert len(progress) == 44
assert all(int(a[0]) < int(b[0]) for a, b in zip(progress, progress[1:]))
assert progress[-1] == ("176239246", "21518", "ffffffff821f249a")
stats = re.findall(r"^runtime-stats .+$", runner, re.M)
assert len(stats) == len(progress) and all("final=0" in line and "accounting-fault=0" in line for line in stats)
assert not re.search(r"^(stop=|native-presenter frame=|runtime-stats final=1)", runner, re.M)
assert "Linux version 6.8.0-151-generic" in serial
assert "rng-seed-host setup-type=9 bytes=32 source=getrandom guest-consumption=unverified sensitive-diagnostics=omitted\n" in runner
assert "virtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=268382208 overlay-cap=268435456 metadata-workspace-bytes=3050576 original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202\n" in runner
samples = list(csv.DictReader(io.StringIO((SNAP / "memory-samples.tsv.prefix").read_text()), delimiter="\t"))
assert len(samples) == 8
assert all(row["pid"] == "14550" and row["starttime"] == "6181371" and row["CmaFree_KiB"] == "515072" for row in samples)

print(json.dumps({
    "schema": "p1-s31-start-saved-verification-v1", "verdict": "PASS",
    "archive_bytes": 40138, "archive_sha256": archive_sha,
    "raw_artifact_hashes_verified": raw_count, "safe_regular_archive_members_verified": 35,
    "sent_once_command_hashes_verified": 9, "earlier_uart_prefix_bytes_unchanged": 28541,
    "launcher_sha256": launcher_sha, "argv_matches_reviewed_plan_and_live_cmdline": True,
    "target_launcher_syntax_plan_and_request_raw": 0,
    "start_utc": (SNAP / "start.utc").read_text().strip(),
    "device_snapshot_start": (SNAP / "capture-start.utc").read_text().strip(),
    "device_snapshot_end": (SNAP / "capture-end.utc").read_text().strip(),
    "receiver_utc": received["utc"],
    "supervisor": supervisor, "runner_initial": initial, "runner_snapshot": live,
    "saved_memory_gate_reproduced": True, "remaining_unreserved_bytes": 8552448,
    "cow_logical_bytes": cow[2], "cow_allocated_bytes_observed": cow[3] * 512,
    "cow_full_cap_reserved_bytes": 256 * 1048576,
    "memory_samples": len(samples), "sampled_memfree_min_kib": min(int(row["MemFree_KiB"]) for row in samples),
    "sampled_cmafree_kib": 515072, "sampled_vmhwm_max_kib": max(int(row["VmHWM_KiB"]) for row in samples),
    "last_printed_retired": int(progress[-1][0]), "last_printed_calls": int(progress[-1][1]),
    "last_runtime_stats": stats[-1], "last_guest_serial_line": serial.splitlines()[-1],
    "final_guest_result": False, "kde_accepted": False,
    "failed_export01_zero_byte_archive_observed": True,
    "scope": "Read-only verification of immutable saved files and replay of the saved memory input. Prefixes and memory samples are bounded historical observations; no physical action or current process liveness inferred."
}, indent=2))
