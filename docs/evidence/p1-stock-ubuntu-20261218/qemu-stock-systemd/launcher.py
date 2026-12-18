#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Bounded stock Ubuntu kernel/initrd/systemd control on a fresh disk copy.

This is QEMU software control, not Skrillex or physical acceptance. The original
systemd boots from a regular ext4 image; the stock getty opens its diagnostic
console. A fresh nonce distinguishes actual command output from echoed input.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import time


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for data in iter(lambda: f.read(1024 * 1024), b""):
            h.update(data)
    return h.hexdigest()


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared-disk", type=Path, required=True)
    parser.add_argument("--qemu-runtime", type=Path, required=True)
    parser.add_argument("--seconds", type=int, default=600)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    prepared = json.loads((args.prepared_disk / "result.json").read_text())
    if prepared.get("status") != "STOCK_DESKTOP_DISK_PREPARED" or args.seconds not in range(60, 1801):
        raise SystemExit("Expected prepared stock disk and bounded duration")
    source_disk, kernel, initrd = (Path(prepared[key]["path"]) for key in ("image", "kernel", "initrd"))
    for path, key in ((source_disk, "image"), (kernel, "kernel"), (initrd, "initrd")):
        if sha(path) != prepared[key]["sha256"]:
            raise SystemExit("Input changed after preparation: " + key)
    args.output.mkdir()
    disk = args.output.resolve() / "run-disk.ext4"
    subprocess.run(["/usr/bin/cp", "--reflink=auto", "--sparse=always", str(source_disk), str(disk)], check=True, timeout=120)
    if sha(disk) != prepared["image"]["sha256"]:
        raise SystemExit("Fresh disk copy differs")
    runtime = args.qemu_runtime.resolve()
    qemu = runtime / "usr/bin/qemu-system-x86_64"
    firmware = runtime / "usr/share/seabios/bios-microvm.bin"
    cmd = [str(qemu), "-L", str(runtime / "usr/share/qemu"), "-bios", str(firmware),
           "-machine", "microvm,accel=tcg,x-option-roms=on,pit=on,pic=on,rtc=on,isa-serial=on,acpi=off",
           "-cpu", "qemu64", "-smp", "1", "-m", "1536", "-kernel", str(kernel), "-initrd", str(initrd),
           "-append", "console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 "
           "root=UUID=" + prepared["filesystem_uuid"] + " ro rootwait systemd.unit=multi-user.target "
           "nolapic noapic acpi=off hpet=disable", "-nodefaults", "-display", "none", "-serial", "stdio",
           "-monitor", "none", "-no-reboot", "-rtc", "base=utc,clock=host",
           "-drive", "id=p1disk,file=" + str(disk) + ",format=raw,if=none", "-device", "virtio-blk-device,drive=p1disk",
           "-netdev", "user,id=p1net", "-device", "virtio-net-device,netdev=p1net,mac=02:53:4b:52:00:02"]
    nonce = secrets.token_hex(16)
    # printf formats separate the nonce from the output marker, so terminal
    # input echo cannot manufacture a complete marker before execution.
    probe = ("stty -echo; printf '\\nP1-UBUNTU-DISK-BEGIN:%s\\n' '" + nonce + "'; "
             "printf 'P1-UBUNTU-DISK-PID1:%s:%s\\n' '" + nonce + "' \"$(cat /proc/1/comm)\"; "
             "printf 'P1-UBUNTU-DISK-KERNEL:%s:%s\\n' '" + nonce + "' \"$(uname -r)\"; "
             "printf 'P1-UBUNTU-DISK-ROOTFS:%s:%s\\n' '" + nonce + "' \"$(findmnt -n -o FSTYPE /)\"; "
             "systemctl is-active dbus systemd-udevd systemd-networkd; "
             "printf 'P1-UBUNTU-DISK-SERVICES:%s:%s\\n' '" + nonce + "' \"$?\"; "
             "systemctl --no-pager --plain --failed; ip -4 addr show; ip route show; "
             "dpkg-query -W systemd libc6 apt plasma-desktop plasma-workspace kwin-wayland libgl1-mesa-dri mesa-libgallium konsole dolphin; "
             "printf 'P1-UBUNTU-DISK-PACKAGES:%s:%s\\n' '" + nonce + "' \"$?\"; "
             "printf 'P1-UBUNTU-DISK-END:%s\\n' '" + nonce + "'; stty echo\n")
    env = dict(os.environ, LD_LIBRARY_PATH=str(runtime / "usr/lib/x86_64-linux-gnu") + ":" + str(runtime.parent / "compat"))
    record = {"schema": "p1-qemu-stock-ubuntu-desktop-control-v1", "start_utc": utc(),
              "recipe_sha256": sha(Path(__file__)), "purpose": "Original stock kernel/initrd and systemd boot from ext4",
              "backend": "QEMU TCG software emulation", "skrillex_execution": False, "physical_execution": False,
              "kde_session_acceptance": False, "hardware_acceleration_acceptance": False,
              "command": cmd, "qemu_sha256": sha(qemu), "firmware_sha256": sha(firmware),
              "kernel_sha256": sha(kernel), "initrd_sha256": sha(initrd),
              "source_disk_sha256": prepared["image"]["sha256"], "nonce": nonce,
              "wall_bound_seconds": args.seconds, "ld_library_path": env["LD_LIBRARY_PATH"],
              "probe_sent": False, "completion_triggered_stop": False}
    serial, runner = args.output / "serial.log", args.output / "runner.log"
    begin = time.monotonic()
    with serial.open("xb") as out, runner.open("xb") as err:
        process = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=out, stderr=err, env=env)
        record["pid"] = process.pid
        record["proc_starttime"] = Path(f"/proc/{process.pid}/stat").read_text().split()[21]
        (args.output / "started.json").write_text(json.dumps(record, indent=2) + "\n")
        while process.poll() is None and time.monotonic() - begin < args.seconds:
            raw = serial.read_bytes()
            plain = re.sub(rb"\x1b\[[0-9;?]*[A-Za-z]", b"", raw)
            if not record["probe_sent"] and re.search(rb"root@skrillex-ubuntu:[^\r\n]*# ", plain):
                record["serial_prefix_bytes_before_input"] = len(raw)
                record["serial_prefix_sha256_before_input"] = hashlib.sha256(raw).hexdigest()
                (args.output / "guest-input.txt").write_text(probe)
                process.stdin.write(probe.encode())
                process.stdin.flush()
                record["probe_sent"] = True
                record["probe_sent_utc"] = utc()
            if record["probe_sent"] and ("\nP1-UBUNTU-DISK-END:" + nonce + "\r\n").encode() in raw[record["serial_prefix_bytes_before_input"]:]:
                record["completion_triggered_stop"] = True
                break
            time.sleep(0.5)
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
                record["forced_kill"] = True
        record["exit_code"] = process.returncode
    text = serial.read_text(errors="replace")
    markers = ["P1-UBUNTU-DISK-BEGIN:" + nonce,
               "P1-UBUNTU-DISK-PID1:" + nonce + ":systemd",
               "P1-UBUNTU-DISK-KERNEL:" + nonce + ":6.8.0-151-generic",
               "P1-UBUNTU-DISK-ROOTFS:" + nonce + ":ext4",
               "P1-UBUNTU-DISK-SERVICES:" + nonce + ":0",
               "P1-UBUNTU-DISK-PACKAGES:" + nonce + ":0",
               "P1-UBUNTU-DISK-END:" + nonce]
    positions = [text.find(marker) for marker in markers]
    record["markers"] = {marker: marker in text for marker in markers}
    record["control_pass"] = record["probe_sent"] and all(p >= 0 for p in positions) and positions == sorted(positions)
    record["elapsed_seconds"] = round(time.monotonic() - begin, 6)
    record["end_utc"] = utc()
    record["final_disk_sha256"] = sha(disk)
    record["source_disk_unchanged"] = sha(source_disk) == prepared["image"]["sha256"]
    record["artifacts"] = {p.name: {"bytes": p.stat().st_size, "sha256": sha(p)} for p in args.output.iterdir() if p.is_file() and p != disk}
    (args.output / "result.json").write_text(json.dumps(record, indent=2) + "\n")
    print(json.dumps(record, indent=2), flush=True)
    return 0 if record["control_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
