#!/usr/bin/env python3
"""Bound one owned preparation/transfer process and retain its exact output."""
import datetime
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()

def save(path, value):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2)
        stream.write("\n")

def main():
    base = Path(__file__).resolve().parent
    phase, seconds, *command = sys.argv[1:]
    if phase not in {"prepare", "sftp"} or not command:
        raise ValueError("Unexpected phase or empty command")
    bound = int(seconds)
    if not 1 <= bound <= 3600:
        raise ValueError("Invalid wall bound")
    record = {"phase": phase, "command": command, "wall_bound_seconds": bound,
              "start_utc": now(), "supervisor_pid": os.getpid()}
    begin = time.monotonic()
    with (base / (phase + ".stdout")).open("xb") as stdout, \
         (base / (phase + ".stderr")).open("xb") as stderr:
        child = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=stdout,
                                 stderr=stderr, start_new_session=True)
        record["child_pid"] = child.pid
        save(base / (phase + ".started.json"), record)
        try:
            record["exit_code"] = child.wait(timeout=bound)
            record["timed_out"] = False
        except subprocess.TimeoutExpired:
            record["timed_out"] = True
            os.killpg(child.pid, signal.SIGTERM)
            try:
                record["exit_code"] = child.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(child.pid, signal.SIGKILL)
                record["exit_code"] = child.wait(timeout=10)
    record.update(end_utc=now(), elapsed_seconds=time.monotonic() - begin)
    save(base / (phase + ".result.json"), record)
    print(json.dumps(record), flush=True)
    return 0 if record["exit_code"] == 0 and not record["timed_out"] else 1

if __name__ == "__main__":
    raise SystemExit(main())
