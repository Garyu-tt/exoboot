#!/usr/bin/env python3
"""Synthetic local FIFO tests only; never contacts or emulates Switch execution."""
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
records = []
with tempfile.TemporaryDirectory(prefix="acceptance-synthetic-", dir=HERE) as tmp:
    root = Path(tmp)
    # This fixture records bytes; it never interprets the guest command.
    c = root / "fixture.c"
    c.write_text('#include <fcntl.h>\n#include <unistd.h>\nint main(int argc,char **argv){(void)argc;int f=open(argv[1],O_WRONLY|O_CREAT|O_APPEND,0600);char b[512];ssize_t n;while((n=read(0,b,sizeof b))>0){if(write(f,b,(size_t)n)!=n)return 2;}return 0;}\n')
    runtime = root / "runtime"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", str(c), "-o", str(runtime)], check=True)
    digest = hashlib.sha256(runtime.read_bytes()).hexdigest()
    mux = root / "applets"
    mux.write_text('#!/bin/sh\nif [ "$1" = timeout ] && [ -n "${P0_SYNTHETIC_REPLACE_FIFO:-}" ]; then mv "$P0_SYNTHETIC_REPLACE_FIFO" "$P0_SYNTHETIC_REPLACE_FIFO.old"; mkfifo "$P0_SYNTHETIC_REPLACE_FIFO"; fi\nexec "$@"\n')
    mux.chmod(0o700)
    for number, name in enumerate(["delivery", "wrong_hash", "missing_prompt", "finished", "old_nonce", "blocked_open"], 1):
        sample = root / ("sample-" + str(number))
        sample.mkdir()
        fifo = sample / "input"
        os.mkfifo(fifo)
        keeper = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
        reader = os.open(fifo, os.O_RDONLY)
        before = (b"synthetic fixture only\n" + (nonce.encode() + b"\n" if name == "old_nonce" else b"") +
                  (b"not a prompt" if name == "missing_prompt" else b"skrillex-p0# "))
        serial = sample / "serial.log"
        serial.write_bytes(before)
        captured = sample / "captured-input"
        with serial.open("ab") as out:
            child = subprocess.Popen([str(runtime), str(captured), "--serial-stdin"], stdin=reader, stdout=out, stderr=subprocess.DEVNULL)
        os.close(reader)
        (sample / "runner-pid").write_text(str(child.pid) + "\n")
        if name == "finished":
            (sample / "raw-status").write_text("3\n")
        env = dict(os.environ, P0_ACCEPT_BUSYBOX=str(mux))
        if name == "blocked_open":
            env["P0_SYNTHETIC_REPLACE_FIFO"] = str(fifo)
        start = time.monotonic()
        result = subprocess.run(["sh", str(HERE / "guest-accept-once.sh"), str(sample), str(runtime),
                                 "0" * 64 if name == "wrong_hash" else digest, nonce, str(len(before))],
                                env=env, capture_output=True, timeout=8)
        elapsed = time.monotonic() - start
        try:
            if name == "delivery":
                assert result.returncode == 0, result.stderr
                for _ in range(100):
                    if captured.exists() and captured.stat().st_size:
                        break
                    time.sleep(.005)
                command = (sample / "acceptance-once/command.txt").read_bytes()
                assert captured.read_bytes() == command and command.count(b"\n") == 1
                receipt = json.loads((sample / "acceptance-once/delivery.json").read_text())
                assert receipt["writer_status"] == 0 and receipt["identity_after_valid"] and not receipt["guest_acknowledgement_claimed"]
                replay = subprocess.run(["sh", str(HERE / "guest-accept-once.sh"), str(sample), str(runtime), digest, nonce, str(len(before))], env=env, capture_output=True, timeout=3)
                assert replay.returncode != 0 and captured.read_bytes() == command
                response = b"\r\nP0-BEGIN:" + nonce.encode() + b"\r\nx86_64\r\n6.12.117-skrillex-p0\r\nP0-ARITH:346\r\nP0-END:" + nonce.encode() + b"\r\nskrillex-p0# "
                assert mod.observe(receipt, before, before + command + response)["complete_expected_response_pattern"]
                for bad in [command, response.replace(b"x86_64", b"aarch64"), response.replace(b"6.12.117-skrillex-p0", b"4.9.140-l4t"), response.replace(b"346", b"345"), response[:-13], response.replace(nonce.encode(), b"0" * 32)]:
                    assert not mod.observe(receipt, before, before + bad)["complete_expected_response_pattern"]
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
result = {"scope": "Synthetic local FIFO/process tests, using host POSIX shell and GNU applets through a multiplexer. No BusyBox binary was available locally; no physical commands or guest execution occurred.",
          "cases": records, "response_parser": "Valid complete block accepted as pattern only; echo-only, wrong arch/kernel/arithmetic/nonce, missing subsequent prompt and changed prefix rejected.",
          "files": {name: hashlib.sha256((HERE / name).read_bytes()).hexdigest() for name in ["guest-accept-once.sh", "guest-accept-observe.py"]}}
(HERE / "guest-accept-local-validation.json").write_text(json.dumps(result, indent=2) + "\n")
print(json.dumps(result, indent=2))
