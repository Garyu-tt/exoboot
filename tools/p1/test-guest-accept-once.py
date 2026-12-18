#!/usr/bin/env python3
"""Real local FIFO/process controls; no guest execution or physical device access.

With --busybox, every applet (including the timed child shell) uses that binary.
An optional test-only multiplexer schedules real process/file changes after FIFO
open; it never replaces /proc, a hash, inode, command line or identity result.
Without --busybox the same cases use the host POSIX shell and GNU applets.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time

NONCE = "0123456789abcdef0123456789abcdef"
KERNEL_TAIL = b"\r\n[  123.000000] random: crng init done\r\n"
FIXTURE = r'''
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
static volatile sig_atomic_t action;
static void signal_action(int sig) { action = sig; }
static void mark(const char *name) {
    int fd = open(getenv(name), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0 || write(fd, "ready\n", 6) != 6) _exit(10);
    close(fd);
}
int main(int argc, char **argv) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa); sa.sa_handler = signal_action;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGUSR1, &sa, NULL) || sigaction(SIGUSR2, &sa, NULL) ||
        sigaction(SIGWINCH, &sa, NULL) || sigaction(SIGURG, &sa, NULL)) return 11;
    int captured = open(getenv("P1_CAPTURED"), O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (captured < 0) return 12;
    mark("P1_READY");
    for (;;) {
        int next = action; action = 0;
        if (next == SIGUSR1) {
            if (argc < 2) return 13;
            argv[argc-1][0] = argv[argc-1][0] == 'I' ? 'i' : 'I';
        } else if (next == SIGUSR2) {
            int fd = open(getenv("P1_RUNTIME"), O_RDONLY);
            if (fd < 0 || mmap(NULL, 4096, PROT_READ, MAP_PRIVATE, fd, 0) == MAP_FAILED) return 14;
            close(fd);
        } else if (next == SIGWINCH) {
            close(STDIN_FILENO);
        } else if (next == SIGURG) {
            int fd = open(getenv("P1_OTHER_STDOUT"), O_WRONLY | O_CREAT, 0600);
            if (fd < 0 || dup2(fd, STDOUT_FILENO) < 0) return 15;
            close(fd);
        }
        if (next) mark("P1_CHANGED");
        if (getenv("P1_PAUSE_READ") || next == SIGWINCH) {
            struct timespec delay = {0, 10000000}; nanosleep(&delay, NULL);
            continue;
        }
        struct pollfd input = {STDIN_FILENO, POLLIN, 0};
        int ready = poll(&input, 1, 25);
        if (ready > 0 && (input.revents & POLLIN)) {
            char bytes[512]; ssize_t n = read(STDIN_FILENO, bytes, sizeof bytes);
            if (n > 0 && write(captured, bytes, (size_t)n) != n) return 16;
        } else if (ready < 0 && errno != EINTR) return 17;
        else if (ready > 0) {struct timespec delay = {0, 1000000}; nanosleep(&delay, NULL);}
    }
}
'''

HOOK = r'''#!/usr/bin/env python3
import os, pathlib, signal, sys, time
kind, where = sys.argv[1:]
sample = pathlib.Path(os.environ["P1_SAMPLE"])
once = sample / "mutation-once"
try: fd = os.open(once, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
except FileExistsError: sys.exit(0)
os.close(fd)
pid = int((sample / "runner-pid").read_text())
(sample / "mutation-phase").write_text(where + "\n")
sig = {"argv": signal.SIGUSR1, "mapping": signal.SIGUSR2,
       "stdin": signal.SIGWINCH, "stdout": signal.SIGURG}.get(kind)
if sig:
    os.kill(pid, sig)
    deadline = time.monotonic() + 1
    while not (sample / "changed").exists():
        if time.monotonic() > deadline: raise RuntimeError("fixture did not acknowledge mutation")
        time.sleep(.002)
elif kind == "runtime_hash":
    with pathlib.Path(os.environ["P1_RUNTIME"]).open("ab") as f: f.write(b"hash-change")
elif kind == "runtime_inode":
    target = pathlib.Path(os.environ["P1_RUNTIME"])
    replacement = target.with_suffix(".replacement")
    replacement.write_bytes(target.read_bytes()); replacement.chmod(0o700)
    replacement.replace(target)
elif kind == "loader_inode":
    target = pathlib.Path(os.environ["P1_LOADER"])
    replacement = target.with_suffix(".replacement")
    replacement.write_bytes(target.read_bytes()); replacement.chmod(0o700)
    replacement.replace(target)
elif kind == "status": (sample / "raw-status").write_text("3\n")
elif kind == "runner_pid": (sample / "runner-pid").write_text(str(pid + 1) + "\n")
elif kind == "serial_inode":
    data = (sample / "serial.log").read_bytes()
    (sample / "serial.log").rename(sample / "serial.old")
    (sample / "serial.log").write_bytes(data)
elif kind == "prefix":
    with (sample / "serial.log").open("r+b") as f: f.write(b"X")
elif kind == "append":
    with (sample / "serial.log").open("ab") as f: f.write(b"\r\n[  123.000000] random: crng init done\r\n")
else: raise RuntimeError(kind)
'''

MUX = r'''#!/bin/sh
run_applet() {
    if [ -n "$P1_REAL_BUSYBOX" ]; then "$P1_REAL_BUSYBOX" "$@"; else "$@"; fi
}
if [ "$1" = timeout ] && [ "${P1_MUTATION_PHASE:-}" = before_child ]; then
    "$P1_PYTHON" "$P1_HOOK" "$P1_MUTATION" before_child || exit 99
fi
if [ "$1" = stat ] && [ "$2" = -Lc ]; then
    case "$4" in
        /proc/*/fd/3)
            if [ "${P1_MUTATION_PHASE:-}" = after_open ]; then
                run_applet "$@" || exit $?
                "$P1_PYTHON" "$P1_HOOK" "$P1_MUTATION" after_open || exit 99
                exit 0
            fi;;
        /proc/*/fd/1)
            if [ "${P1_MUTATION_PHASE:-}" = block_open ] && [ -n "${p0_cmdline_sha:-}" ]; then
                run_applet "$@" || exit $?
                "$P1_PYTHON" "$P1_HOOK" stdin before_open || exit 99
                exit 0
            fi;;
    esac
fi
if [ -n "$P1_REAL_BUSYBOX" ]; then exec "$P1_REAL_BUSYBOX" "$@"; else exec "$@"; fi
'''


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def wait_file(path, timeout=2):
    deadline = time.monotonic() + timeout
    while not path.exists():
        if time.monotonic() >= deadline:
            raise AssertionError("fixture not ready: " + str(path))
        time.sleep(.005)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--busybox", default="")
    parser.add_argument("--loader", type=Path, default=Path("/lib64/ld-linux-x86-64.so.2"))
    parser.add_argument("--dynamic-fixture", type=Path)
    parser.add_argument("--static-fixture", type=Path)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    sender = Path(__file__).with_name("guest-accept-once.sh").resolve()
    (out / "fixture.c").write_text(FIXTURE)
    (out / "hook.py").write_text(HOOK)
    (out / "applets").write_text(MUX)
    (out / "applets").chmod(0o700)
    binaries = {}
    for name, provided in [("dynamic", args.dynamic_fixture), ("static", args.static_fixture)]:
        binary = out / (name + "-fixture")
        if provided:
            shutil.copyfile(provided, binary); binary.chmod(0o700)
        else:
            command = [os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2"]
            if name == "static": command.append("-static")
            command += [str(out / "fixture.c"), "-o", str(binary)]
            result = subprocess.run(command, capture_output=True, timeout=30)
            (out / (name + "-build.stdout")).write_bytes(result.stdout)
            (out / (name + "-build.stderr")).write_bytes(result.stderr)
            assert result.returncode == 0, result.stderr
        binaries[name] = binary
    records = []
    cases = [
        "direct_static", "direct_dynamic", "private", "private_reordered_options", "private_minimal",
        "private_kernel_tail", "private_append_after_open", "private_alpine_prompt",
        "default_rejects_loader", "wrong_runtime_hash", "wrong_loader_hash", "wrong_loader_path",
        "runtime_not_selected", "runtime_inode_replaced", "unexpected_loader_option",
        "missing_serial_flag", "duplicate_serial_flag", "oversized_cmdline", "newline_argv",
        "missing_prompt", "unknown_prompt", "finished", "old_nonce", "nonce_in_tail",
        "short_serial", "oversized_serial", "prefix_before_child", "argv_before_child",
        "argv_after_open", "mapping_after_open", "runtime_hash_after_open", "runtime_inode_after_open",
        "loader_inode_after_open", "stdin_after_open", "stdout_after_open", "status_after_open",
        "runner_pid_after_open", "serial_inode_after_open", "blocked_open", "blocked_write",
    ]
    successes = set(cases[:8])
    try:
        for number, name in enumerate(cases, 1):
            sample = out / ("sample-" + str(number)); sample.mkdir()
            runtime = sample / "runtime"
            shutil.copyfile(binaries["static" if name == "direct_static" else "dynamic"], runtime)
            runtime.chmod(0o700)
            loader = sample / "loader"
            shutil.copyfile(args.loader.resolve(), loader); loader.chmod(0o700)
            loader_hash, runtime_hash = sha(loader), sha(runtime)
            fifo = sample / "input"; os.mkfifo(fifo)
            keeper = os.open(fifo, os.O_RDWR | os.O_NONBLOCK)
            reader = os.open(fifo, os.O_RDONLY | os.O_NONBLOCK)
            prompt = ("skrillex-p1# " if name.startswith("direct") else
                      "skrillex-alpine# " if name == "private_alpine_prompt" else "skrillex-stock-gpu# ")
            before = b"synthetic real process only\n" + (NONCE.encode() + b"\n" if name == "old_nonce" else b"")
            before += b"wrong prompt" if name == "missing_prompt" else prompt.encode()
            serial = sample / "serial.log"
            initial = before + (KERNEL_TAIL if name in {"private_kernel_tail", "nonce_in_tail"} else b"")
            if name == "nonce_in_tail": initial += NONCE.encode()
            if name == "short_serial": initial = initial[:-1]
            serial.write_bytes(initial)
            if name == "oversized_serial":
                with serial.open("r+b") as f: f.truncate(16777217)
            argv = [str(runtime)]
            if not name.startswith("direct"):
                argv = [str(loader), "--inhibit-cache", "--library-path", str(runtime.parent), str(runtime)]
                if name == "private_reordered_options":
                    argv = [str(loader), "--library-path", str(runtime.parent), "--inhibit-cache", str(runtime)]
                if name == "private_minimal": argv = [str(loader), str(runtime)]
                if name == "unexpected_loader_option": argv = [str(loader), "--argv0", "changed", str(runtime)]
                if name == "runtime_not_selected":
                    other = sample / "other-runtime"; shutil.copyfile(runtime, other); other.chmod(0o700)
                    argv[-1] = str(other); argv += [str(runtime)]
            if name != "missing_serial_flag": argv += ["--serial-stdin"]
            if name == "duplicate_serial_flag": argv += ["--serial-stdin"]
            argv += ["x" * 70000 if name == "oversized_cmdline" else
                     "one\ntwo" if name == "newline_argv" else "identity-sentinel"]
            env = dict(os.environ, P1_CAPTURED=str(sample / "captured"), P1_READY=str(sample / "ready"),
                       P1_CHANGED=str(sample / "changed"), P1_RUNTIME=str(runtime),
                       P1_OTHER_STDOUT=str(sample / "other-stdout"))
            if name == "blocked_write": env["P1_PAUSE_READ"] = "1"
            with serial.open("ab") as output:
                child = subprocess.Popen(argv, stdin=reader, stdout=output, stderr=subprocess.PIPE, env=env)
            os.close(reader)
            (sample / "runner-pid").write_text(str(child.pid) + "\n")
            try:
                wait_file(sample / "ready")
                (sample / "proc-exe.before").write_text(os.readlink(f"/proc/{child.pid}/exe") + "\n")
                (sample / "proc-cmdline.before").write_bytes(Path(f"/proc/{child.pid}/cmdline").read_bytes())
                (sample / "proc-maps.before").write_bytes(Path(f"/proc/{child.pid}/maps").read_bytes())
                if name == "runtime_inode_replaced":
                    replacement = sample / "replacement"; shutil.copyfile(runtime, replacement)
                    replacement.chmod(0o700); replacement.replace(runtime)
                if name == "finished": (sample / "raw-status").write_text("0\n")
                if name == "blocked_open": os.close(keeper); keeper = -1
                if name == "blocked_write":
                    while True:
                        try: os.write(keeper, b"f" * 4096)
                        except BlockingIOError: break
                phase, mutation = "", ""
                if name.endswith("_after_open"):
                    phase, mutation = "after_open", name.removesuffix("_after_open")
                elif name.endswith("_before_child"):
                    phase, mutation = "before_child", name.removesuffix("_before_child")
                if name == "private_append_after_open": mutation = "append"
                if name == "blocked_open": phase, mutation = "block_open", "stdin"
                helper_env = dict(env, P0_ACCEPT_BUSYBOX=str(out / "applets"),
                                  P0_ACCEPT_PROMPT="unexpected# " if name == "unknown_prompt" else prompt,
                                  P1_REAL_BUSYBOX=args.busybox, P1_PYTHON=os.sys.executable,
                                  P1_HOOK=str(out / "hook.py"), P1_SAMPLE=str(sample), P1_LOADER=str(loader),
                                  P1_MUTATION_PHASE=phase, P1_MUTATION=mutation)
                helper_args = [str(sender), str(sample), str(runtime),
                               "0" * 64 if name == "wrong_runtime_hash" else runtime_hash, NONCE, str(len(before))]
                if not name.startswith("direct") and name != "default_rejects_loader":
                    expected_loader = loader
                    if name == "wrong_loader_path":
                        expected_loader = sample / "other-loader"
                        shutil.copyfile(loader, expected_loader); expected_loader.chmod(0o700)
                    helper_args += ["--private-loader", str(expected_loader),
                                    "0" * 64 if name == "wrong_loader_hash" else loader_hash]
                launch = ([args.busybox, "sh"] if args.busybox else ["sh"]) + helper_args
                started = time.monotonic()
                result = subprocess.run(launch, env=helper_env, capture_output=True, timeout=8)
                elapsed = time.monotonic() - started
                (sample / "helper.stdout").write_bytes(result.stdout)
                (sample / "helper.stderr").write_bytes(result.stderr)
                attempt = sample / "acceptance-once"
                receipt = json.loads((attempt / "delivery.json").read_text()) if (attempt / "delivery.json").exists() else None
                if name in successes:
                    assert result.returncode == 0, (name, result.stderr, receipt)
                    command = (attempt / "command.txt").read_bytes()
                    deadline = time.monotonic() + 1
                    while (sample / "captured").stat().st_size != len(command) and time.monotonic() < deadline:
                        time.sleep(.005)
                    assert (sample / "captured").read_bytes() == command
                    assert command.count(b"\n") == 1 and len(command) < 512
                    assert receipt["writer_status"] == 0 and receipt["identity_after_valid"]
                    assert receipt["serial_prewrite_validated"] and not receipt["guest_acknowledgement_claimed"]
                    assert (attempt / "before.serial").read_bytes() == before
                    assert (attempt / "prewrite.serial").read_bytes() == before + (
                        KERNEL_TAIL if name in {"private_kernel_tail", "private_append_after_open"} else b"")
                    identity = json.loads((attempt / "process-identity.json").read_text())
                    assert identity["runtime_sha256"] == runtime_hash
                    assert identity["cmdline_sha256"] == sha(attempt / "identity.initial.cmdline")
                    assert (attempt / "identity.prewrite.cmdline").read_bytes() == (attempt / "identity.initial.cmdline").read_bytes()
                    if not name.startswith("direct"):
                        assert identity["loader_sha256"] == loader_hash
                        assert identity["runtime_mappings_sha256"] == sha(attempt / "identity.initial.runtime-maps")
                        assert (attempt / "identity.prewrite.runtime-maps").read_bytes() == (attempt / "identity.initial.runtime-maps").read_bytes()
                    retry = subprocess.run(launch, env=helper_env, capture_output=True, timeout=3)
                    assert retry.returncode != 0 and (sample / "captured").read_bytes() == command
                else:
                    assert result.returncode != 0, name
                    assert (sample / "captured").stat().st_size == 0, name
                    if phase in {"after_open", "block_open"}:
                        assert (sample / "mutation-phase").read_text().strip() == ("before_open" if phase == "block_open" else phase)
                        assert receipt["write_attempted"] and receipt["writer_status"] != 0
                    if name in {"blocked_open", "blocked_write"}:
                        assert 2.8 <= elapsed < 6, (name, elapsed)
                        assert receipt["result"] == "delivery_uncertain_do_not_retry"
                records.append({"case": name, "exit": result.returncode,
                                "elapsed_seconds": round(elapsed, 6), "result": "PASS",
                                "writer_status": receipt["writer_status"] if receipt else None})
            finally:
                child.terminate()
                try: child.wait(timeout=2)
                except subprocess.TimeoutExpired: child.kill(); child.wait(timeout=2)
                (sample / "fixture.stderr").write_bytes(child.stderr.read())
                if keeper >= 0: os.close(keeper)
    finally:
        summary = {"scope": "Actual local synthetic host processes and FIFOs only; no command interpretation, guest or physical device execution.",
                   "applets": args.busybox or "host shell and GNU applets", "cases": records,
                   "status": "PASS" if len(records) == len(cases) else "FAIL",
                   "helper_sha256": sha(sender), "test_sha256": sha(__file__),
                   "fixture_source_sha256": sha(out / "fixture.c"),
                   "fixture_binaries": {name: {"bytes": path.stat().st_size, "sha256": sha(path)} for name, path in binaries.items()},
                   "loader_source": {"path": str(args.loader.resolve()), "sha256": sha(args.loader)},
                   "mutation_qualification": "Test multiplexer only schedules real changes after actual stat of the open writer fd. All identity data still comes from real /proc/files; no fake inode/hash/argv/map evidence."}
        (out / "validation.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
