#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the stock SDDM/Plasma Wayland session on an isolated QEMU disk.

Uses QEMU and its ordinary 2D VirtIO GPU. TCG is the default CPU engine; an
explicit KVM control reuses existing host virtualization. Neither is evidence
of Skrillex execution or physical GPU acceleration.
Guest packages and source binaries are unchanged. QMP supplies a real virtual
keyboard event sequence; a fresh filename verifies delivery through Konsole.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import socket
import subprocess
import time


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for data in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(data)
    return h.hexdigest()


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


class Qmp:
    def __init__(self, path, log):
        self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.socket.settimeout(5)
        self.socket.connect(str(path))
        self.stream = self.socket.makefile("rwb", buffering=0)
        self.log, self.sequence = log, 0
        self.receive()
        self.command("qmp_capabilities")

    def receive(self):
        data = self.stream.readline()
        if not data:
            raise RuntimeError("QMP closed unexpectedly")
        result = json.loads(data)
        self.log.write(json.dumps({"utc": utc(), "received": result}) + "\n")
        self.log.flush()
        return result

    def command(self, name, arguments=None):
        self.sequence += 1
        request = {"execute": name, "id": self.sequence}
        if arguments is not None:
            request["arguments"] = arguments
        self.log.write(json.dumps({"utc": utc(), "sent": request}) + "\n")
        self.log.flush()
        self.stream.write(json.dumps(request).encode() + b"\n")
        while True:
            response = self.receive()
            if response.get("id") == self.sequence:
                if "error" in response:
                    raise RuntimeError("QMP " + name + ": " + json.dumps(response["error"]))
                return response.get("return")

    def keyboard(self, text):
        codes = {" ": "spc", "/": "slash", "-": "minus", "\n": "ret"}
        for character in text:
            code = codes.get(character, character)
            if character not in "abcdefghijklmnopqrstuvwxyz0123456789 /-\n":
                raise ValueError("Unmapped keyboard character")
            self.command("send-key", {"keys": [{"type": "qcode", "data": code}], "hold-time": 40})
            time.sleep(0.06)

    def close(self):
        self.stream.close()
        self.socket.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared-disk", type=Path, required=True)
    parser.add_argument("--qemu-runtime", type=Path, required=True)
    parser.add_argument("--accel", choices=("tcg", "kvm"), default="tcg")
    parser.add_argument("--seconds", type=int, default=600)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    prepared = json.loads((args.prepared_disk / "result.json").read_text())
    if prepared.get("status") != "STOCK_DESKTOP_DISK_PREPARED" or args.seconds not in range(120, 1801):
        raise SystemExit("Expected prepared stock disk and bounded duration")
    source_disk, kernel, initrd = (Path(prepared[key]["path"]) for key in ("image", "kernel", "initrd"))
    for path, key in ((source_disk, "image"), (kernel, "kernel"), (initrd, "initrd")):
        if sha(path) != prepared[key]["sha256"]:
            raise SystemExit("Input changed after preparation: " + key)
    args.output.mkdir()
    output = args.output.resolve()
    disk = output / "run-disk.ext4"
    subprocess.run(["/usr/bin/cp", "--reflink=auto", "--sparse=always", str(source_disk), str(disk)], check=True, timeout=120)
    if sha(disk) != prepared["image"]["sha256"]:
        raise SystemExit("Fresh disk copy differs")
    runtime = args.qemu_runtime.resolve()
    qemu = runtime / "usr/bin/qemu-system-x86_64"
    firmware = runtime / "usr/share/seabios/bios-microvm.bin"
    qmp_socket = output / "qmp.sock"
    command = [str(qemu), "-L", str(runtime / "usr/share/qemu"), "-bios", str(firmware),
        "-machine", "microvm,accel=" + args.accel + ",x-option-roms=on,pit=on,pic=on,rtc=on,isa-serial=on,acpi=off",
        "-cpu", "host" if args.accel == "kvm" else "qemu64", "-smp", "1", "-m", "2048", "-kernel", str(kernel), "-initrd", str(initrd),
        "-append", "console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 "
        "root=UUID=" + prepared["filesystem_uuid"] + " ro rootwait systemd.unit=graphical.target "
        "nolapic noapic acpi=off hpet=disable", "-nodefaults", "-display", "none", "-serial", "stdio",
        "-qmp", "unix:" + str(qmp_socket) + ",server=on,wait=off", "-monitor", "none", "-no-reboot",
        "-rtc", "base=utc,clock=host", "-global", "virtio-mmio.force-legacy=false",
        "-drive", "id=p1disk,file=" + str(disk) + ",format=raw,if=none", "-device", "virtio-blk-device,drive=p1disk",
        "-netdev", "user,id=p1net", "-device", "virtio-net-device,netdev=p1net,mac=02:53:4b:52:00:02",
        "-device", "virtio-gpu-device,edid=off,event_idx=off,indirect_desc=off,packed=off,queue_reset=off,"
        "any_layout=off,notify_on_empty=off,max_outputs=1,xres=1280,yres=720",
        # A fifth microvm endpoint would use IRQ8 and collide with the RTC in
        # this PIC-only fixture. Keyboard occupies IRQ9; GPU/net/block10/11/12.
        "-device", "virtio-keyboard-device"]
    nonce = secrets.token_hex(16)
    user = "/usr/sbin/runuser -u p1 -- env XDG_RUNTIME_DIR=/run/user/1000 DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus "
    probe = (
        "stty -echo; printf '\\nP1-PLASMA-BEGIN:%s\\n' '" + nonce + "'; "
        "printf 'P1-PLASMA-PID1:%s:%s\\n' '" + nonce + "' \"$(cat /proc/1/comm)\"; "
        "printf 'P1-PLASMA-KERNEL:%s:%s\\n' '" + nonce + "' \"$(uname -r)\"; "
        "for n in $(seq 1 180); do if pgrep -u 1000 -x kwin_wayland >/dev/null && "
        "pgrep -u 1000 -x plasmashell >/dev/null && [ -S /run/user/1000/wayland-0 ] && "
        + user + "systemctl --user is-active --quiet plasma-workspace-wayland.target; then break; fi; sleep 1; done; "
        "pgrep -u 1000 -x kwin_wayland >/dev/null && pgrep -u 1000 -x plasmashell >/dev/null && "
        "[ -S /run/user/1000/wayland-0 ] && systemctl is-active --quiet sddm; "
        "printf 'P1-PLASMA-SESSION:%s:%s\\n' '" + nonce + "' \"$?\"; "
        + user + "/usr/lib/qt5/bin/qdbus org.kde.KWin /KWin supportInformation > /tmp/p1-kwin-support.txt 2>&1; "
        "printf 'P1-PLASMA-SUPPORT:%s:%s\\n' '" + nonce + "' \"$?\"; cat /tmp/p1-kwin-support.txt; "
        + user + "systemctl --user show-environment | grep -E '^(DISPLAY|WAYLAND_DISPLAY|XDG_SESSION_TYPE|QT_QPA_PLATFORM)='; "
        # The existing user manager owns the actual graphical environment.
        # Launch through it instead of inventing an incomplete serial-shell
        # environment (the first control correctly retained that failure).
        + user + "systemd-run --user --collect --unit=p1-dolphin /usr/bin/dolphin --new-window /home/p1; "
        "for n in $(seq 1 30); do if pgrep -u 1000 -x dolphin >/dev/null; then break; fi; sleep 1; done; "
        "sleep 8; "
        "printf 'P1-PLASMA-READY:%s\\n' '" + nonce + "'\n")
    final_probe = (
        "pgrep -u 1000 -x konsole >/dev/null && pgrep -u 1000 -x dolphin >/dev/null; "
        "printf 'P1-PLASMA-APPS:%s:%s\\n' '" + nonce + "' \"$?\"; "
        "test \"$(stat -c %u /tmp/p1-keyboard-" + nonce + " 2>/dev/null)\" = 1000; printf 'P1-PLASMA-KEYBOARD:%s:%s\\n' '" + nonce + "' \"$?\"; "
        "stat /tmp/p1-keyboard-" + nonce + "; "
        "ls -l /dev/dri /dev/input; cat /proc/bus/input/devices; loginctl seat-status seat0 --no-pager; "
        "loginctl list-sessions --no-pager; ps -u p1 -o pid,comm,args; "
        "lsmod; free -m; systemctl --no-pager --plain --failed; "
        "journalctl -b -u sddm --no-pager -n 120; "
        + user + "journalctl --user -b --no-pager -n 180; "
        + user + "systemctl --user --no-pager status p1-dolphin.service; "
        "printf 'P1-PLASMA-END:%s\\n' '" + nonce + "'; stty echo\n")
    if len(probe.encode()) >= 4000 or len(final_probe.encode()) >= 4000:
        raise RuntimeError("Serial canonical input line exceeds safe limit")
    env = dict(os.environ, LD_LIBRARY_PATH=str(runtime / "usr/lib/x86_64-linux-gnu") + ":" + str(runtime.parent / "compat"),
               QEMU_MODULE_DIR=str(runtime / "usr/lib/x86_64-linux-gnu/qemu"))
    record = {"schema": "p1-qemu-stock-plasma-control-v1", "start_utc": utc(),
        "recipe_sha256": sha(Path(__file__)), "purpose": "Stock SDDM Plasma Wayland, applications and input software control",
        "backend": "QEMU " + args.accel + " CPU with standard 2D VirtIO GPU; no host 3D acceleration",
        "skrillex_execution": False, "physical_execution": False, "hardware_acceleration_acceptance": False,
        "guest_source_patches": [], "guest_renderer_override_environment": {},
        "command": command, "qemu_sha256": sha(qemu), "firmware_sha256": sha(firmware),
        "kernel_sha256": sha(kernel), "initrd_sha256": sha(initrd), "source_disk_sha256": sha(source_disk),
        "nonce": nonce, "wall_bound_seconds": args.seconds, "ld_library_path": env["LD_LIBRARY_PATH"],
        "qemu_module_dir": env["QEMU_MODULE_DIR"], "probe_sent": False, "final_probe_sent": False,
        "completion_triggered_stop": False, "qmp_keyboard_sent": False}
    serial, runner = output / "serial.log", output / "runner.log"
    begin = time.monotonic()
    process, qmp = None, None
    with serial.open("xb") as out, runner.open("xb") as err, (output / "qmp.jsonl").open("x") as qlog:
        try:
            process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=out, stderr=err, env=env)
            record["pid"] = process.pid
            record["proc_starttime"] = Path(f"/proc/{process.pid}/stat").read_text().split()[21]
            (output / "started.json").write_text(json.dumps(record, indent=2) + "\n")
            while process.poll() is None and time.monotonic() - begin < args.seconds:
                raw = serial.read_bytes()
                plain = re.sub(rb"\x1b\[[0-9;?]*[A-Za-z]", b"", raw)
                if not record["probe_sent"] and re.search(rb"root@skrillex-ubuntu:[^\r\n]*# ", plain):
                    record["serial_prefix_bytes_before_input"] = len(raw)
                    record["serial_prefix_sha256_before_input"] = hashlib.sha256(raw).hexdigest()
                    (output / "guest-input.txt").write_text(probe)
                    process.stdin.write(probe.encode()); process.stdin.flush()
                    record["probe_sent"], record["probe_sent_utc"] = True, utc()
                if record["probe_sent"] and not record["final_probe_sent"] and ("\nP1-PLASMA-READY:" + nonce + "\r\n").encode() in raw[record["serial_prefix_bytes_before_input"]:]:
                    qmp = Qmp(qmp_socket, qlog)
                    record["qmp_running_status"] = qmp.command("query-status")
                    qmp.command("screendump", {"filename": str(output / "plasma-desktop.png"), "format": "png"})
                    # Original org.kde.konsole.desktop declares Ctrl+Alt+T.
                    # Launch through a real user shortcut so the compositor
                    # supplies ordinary focus/activation, rather than assuming
                    # a background service window received keyboard focus.
                    qmp.command("send-key", {"keys": [{"type": "qcode", "data": key} for key in ("ctrl", "alt", "t")], "hold-time": 100})
                    record["qmp_terminal_shortcut_utc"] = utc()
                    time.sleep(12)
                    qmp.command("screendump", {"filename": str(output / "plasma-before-input.png"), "format": "png"})
                    keyboard = "touch /tmp/p1-keyboard-" + nonce + "\n"
                    (output / "qmp-keyboard-input.txt").write_text(keyboard)
                    qmp.keyboard(keyboard)
                    record["qmp_keyboard_sent"], record["qmp_keyboard_sent_utc"] = True, utc()
                    time.sleep(3)
                    qmp.command("screendump", {"filename": str(output / "plasma-after-input.png"), "format": "png"})
                    (output / "guest-final-input.txt").write_text(final_probe)
                    process.stdin.write(final_probe.encode()); process.stdin.flush()
                    record["final_probe_sent"] = True
                if record["final_probe_sent"] and ("\nP1-PLASMA-END:" + nonce + "\r\n").encode() in raw:
                    record["completion_triggered_stop"] = True
                    break
                time.sleep(0.5)
        except Exception as error:
            record["supervisor_error"] = repr(error)
        finally:
            if qmp:
                qmp.close()
            if process and process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill(); process.wait(); record["forced_kill"] = True
            record["exit_code"] = process.returncode if process else None
    raw = serial.read_bytes()
    text = raw[record.get("serial_prefix_bytes_before_input", len(raw)):].decode(errors="replace").replace("\r\n", "\n")
    markers = ["P1-PLASMA-BEGIN:" + nonce, "P1-PLASMA-PID1:" + nonce + ":systemd",
        "P1-PLASMA-KERNEL:" + nonce + ":6.8.0-151-generic", "P1-PLASMA-SESSION:" + nonce + ":0",
        "P1-PLASMA-SUPPORT:" + nonce + ":0", "P1-PLASMA-READY:" + nonce,
        "P1-PLASMA-APPS:" + nonce + ":0", "P1-PLASMA-KEYBOARD:" + nonce + ":0", "P1-PLASMA-END:" + nonce]
    positions = [text.find(marker) for marker in markers]
    record["markers"] = {marker: marker in text for marker in markers}
    record["session_and_input_control_pass"] = record["completion_triggered_stop"] and all(p >= 0 for p in positions) and positions == sorted(positions)
    record["elapsed_seconds"], record["end_utc"] = round(time.monotonic() - begin, 6), utc()
    record["source_disk_unchanged"] = sha(source_disk) == prepared["image"]["sha256"]
    record["final_disk_sha256"] = sha(disk)
    record["artifacts"] = {p.name: {"bytes": p.stat().st_size, "sha256": sha(p)} for p in output.iterdir() if p.is_file() and p != disk}
    (output / "result.json").write_text(json.dumps(record, indent=2) + "\n")
    print(json.dumps(record, indent=2), flush=True)
    return 0 if record["session_and_input_control_pass"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
