#!/usr/bin/env python3
"""Synthetic local FIFO/process tests only; no physical or guest execution."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("observe", HERE / "guest-accept-observe.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
nonce = "0123456789abcdef0123456789abcdef"
kernel_tail = b"\r\n[  123.000000] random: crng init done\r\n"
sender = HERE / "guest-accept-once-v2.sh"
records = []
subprocess.run(["sh", "-n", str(sender)], check=True)
with tempfile.TemporaryDirectory(prefix="acceptance-v2-synthetic-", dir=HERE) as tmp:
    root = Path(tmp)
    # This fixture only records received bytes; it never interprets a command.
    c = root / "fixture.c"
    c.write_text('#include <fcntl.h>\n#include <unistd.h>\nint main(int argc,char **argv){(void)argc;int f=open(argv[1],O_WRONLY|O_CREAT|O_APPEND,0600);char b[512];ssize_t n;while((n=read(0,b,sizeof b))>0){if(write(f,b,(size_t)n)!=n)return 2;}return 0;}\n')
    runtime = root / "runtime"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(c), "-o", str(runtime)], check=True)
    digest = hashlib.sha256(runtime.read_bytes()).hexdigest()
    mux = root / "applets"
    mux.write_text('''#!/bin/sh
if [ "$1" = timeout ]; then
    case "${P0_SYNTHETIC_ACTION:-}" in
        replace_fifo) mv "$P0_SYNTHETIC_FIFO" "$P0_SYNTHETIC_FIFO.old"; mkfifo "$P0_SYNTHETIC_FIFO";;
        append_kernel) printf '\\r\\n[  123.000000] random: crng init done\\r\\n' >> "$P0_SYNTHETIC_SERIAL";;
        change_prefix) printf X | dd of="$P0_SYNTHETIC_SERIAL" bs=1 count=1 conv=notrunc status=none;;
        replace_serial) mv "$P0_SYNTHETIC_SERIAL" "$P0_SYNTHETIC_SERIAL.old"; cp "$P0_SYNTHETIC_SERIAL.old" "$P0_SYNTHETIC_SERIAL";;
    esac
fi
exec "$@"
''')
    mux.chmod(0o700)
    cases = ["delivery", "kernel_tail", "kernel_append_before_child", "wrong_hash", "missing_prompt", "finished", "old_nonce", "nonce_in_kernel_tail", "shorter_than_observed", "uart_over_limit", "prefix_changed_before_child", "serial_replaced_before_child", "blocked_open"]
    successes = {"delivery", "kernel_tail", "kernel_append_before_child"}
    for number, name in enumerate(cases, 1):
        sample = root / ("sample-" + str(number))
        sample.mkdir()
        fifo = sample / "input"
        os.mkfifo(fifo)
        keeper = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
        reader = os.open(fifo, os.O_RDONLY)
        before = (b"synthetic fixture only\n" + (nonce.encode() + b"\n" if name == "old_nonce" else b"") +
                  (b"not a prompt" if name == "missing_prompt" else b"skrillex-p0# "))
        serial = sample / "serial.log"
        initial = before
        if name == "kernel_tail":
            initial += kernel_tail
        elif name == "nonce_in_kernel_tail":
            initial += kernel_tail + nonce.encode() + b"\n"
        elif name == "shorter_than_observed":
            initial = before[:-1]
        serial.write_bytes(initial)
        if name == "uart_over_limit":
            with serial.open("r+b") as f:
                f.truncate(16777217)
        captured = sample / "captured-input"
        with serial.open("ab") as out:
            child = subprocess.Popen([str(runtime), str(captured), "--serial-stdin"], stdin=reader, stdout=out, stderr=subprocess.DEVNULL)
        os.close(reader)
        (sample / "runner-pid").write_text(str(child.pid) + "\n")
        if name == "finished":
            (sample / "raw-status").write_text("3\n")
        actions = {"blocked_open": "replace_fifo", "kernel_append_before_child": "append_kernel", "prefix_changed_before_child": "change_prefix", "serial_replaced_before_child": "replace_serial"}
        env = dict(os.environ, P0_ACCEPT_BUSYBOX=str(mux), P0_SYNTHETIC_ACTION=actions.get(name, ""),
                   P0_SYNTHETIC_SERIAL=str(serial), P0_SYNTHETIC_FIFO=str(fifo))
        start = time.monotonic()
        result = subprocess.run(["sh", str(sender), str(sample), str(runtime),
                                 "0" * 64 if name == "wrong_hash" else digest, nonce, str(len(before))],
                                env=env, capture_output=True, timeout=8)
        elapsed = time.monotonic() - start
        try:
            if name in successes:
                assert result.returncode == 0, (name, result.stderr)
                for _ in range(100):
                    if captured.exists() and captured.stat().st_size:
                        break
                    time.sleep(.005)
                attempt = sample / "acceptance-once"
                command = (attempt / "command.txt").read_bytes()
                assert captured.read_bytes() == command and command.count(b"\n") == 1
                receipt = json.loads((attempt / "delivery.json").read_text())
                assert receipt["schema"] == "p0-guest-input-delivery-v2"
                assert receipt["writer_status"] == 0 and receipt["identity_after_valid"]
                assert not receipt["guest_acknowledgement_claimed"]
                assert (attempt / "before.serial").read_bytes() == before
                prewrite = (attempt / "prewrite.serial").read_bytes()
                assert prewrite == before + (kernel_tail if name != "delivery" else b"")
                assert receipt["serial_prewrite_validated"]
                assert receipt["serial_prewrite_bytes"] == len(prewrite)
                assert receipt["serial_prewrite_sha256"] == hashlib.sha256(prewrite).hexdigest()
                # Both versions share the same reservation; neither may retry.
                for retry_sender in [sender, HERE / "guest-accept-once.sh"]:
                    replay = subprocess.run(["sh", str(retry_sender), str(sample), str(runtime), digest, nonce, str(len(before))], env=env, capture_output=True, timeout=3)
                    assert replay.returncode != 0 and captured.read_bytes() == command
                response = b"\r\nP0-BEGIN:" + nonce.encode() + b"\r\nx86_64\r\n6.12.117-skrillex-p0\r\nP0-ARITH:346\r\nP0-END:" + nonce.encode() + b"\r\nskrillex-p0# "
                assert mod.observe(receipt, before, prewrite + command + response)["complete_expected_response_pattern"]
                for bad in [command, response.replace(b"x86_64", b"aarch64"), response.replace(b"6.12.117-skrillex-p0", b"4.9.140-l4t"), response.replace(b"346", b"345"), response[:-13], response.replace(nonce.encode(), b"0" * 32)]:
                    assert not mod.observe(receipt, before, prewrite + bad)["complete_expected_response_pattern"]
                try:
                    mod.observe(receipt, before, b"other prefix" + response)
                    raise AssertionError("prefix substitution accepted")
                except ValueError:
                    pass
            else:
                assert result.returncode != 0, name
                assert not captured.exists() or not captured.stat().st_size, name
                if name == "blocked_open":
                    receipt = json.loads((sample / "acceptance-once/delivery.json").read_text())
                    assert elapsed < 6 and receipt["write_attempted"] and receipt["writer_status"] != 0
                    assert receipt["result"] == "delivery_uncertain_do_not_retry"
            records.append({"case": name, "exit": result.returncode, "elapsed_seconds": round(elapsed, 3), "result": "PASS"})
        finally:
            child.terminate()
            child.wait(timeout=2)
            os.close(keeper)
result = {
    "scope": "Synthetic local FIFO/process tests with host POSIX shell and GNU applets through a multiplexer. No physical commands or guest execution occurred. BusyBox runtime compatibility remains a separate host check.",
    "cases": records,
    "response_parser": "Unchanged observer accepts complete nonce/architecture/kernel/arithmetic/prompt block after retained kernel text. Echo-only, wrong arch/kernel/arithmetic/nonce, missing subsequent prompt and changed prefix rejected.",
    "files": {name: hashlib.sha256((HERE / name).read_bytes()).hexdigest() for name in ["guest-accept-once-v2.sh", "guest-accept-once.sh", "guest-accept-observe.py", "test-guest-accept-v2-local.py"]},
}
(HERE / "guest-accept-v2-local-validation.json").write_text(json.dumps(result, indent=2) + "\n")
print(json.dumps(result, indent=2))
