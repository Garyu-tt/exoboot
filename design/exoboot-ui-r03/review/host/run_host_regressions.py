#!/usr/bin/env python3
"""Run only the reviewed synthetic host suite after an explicit review gate.

Run from the repository root with --reviewed-freeze and a new --output directory. This runner
does not import USB, launch a production gateway, install anything, or compile.
The listed tests use in-memory clients and ephemeral loopback HTTP/WebSockets.
"""
import argparse
import datetime
import hashlib
import importlib.metadata
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reviewed-freeze", required=True)
    parser.add_argument("--output", required=True, help="New result directory; existing paths are refused")
    args = parser.parse_args()
    directory = Path(__file__).resolve().parent
    repo = directory.parents[3]
    freeze = directory / "host-source-freeze.json"
    digest = hashlib.sha256(freeze.read_bytes()).hexdigest()
    if not re.fullmatch(r"[0-9a-f]{64}", args.reviewed_freeze) or digest != args.reviewed_freeze:
        raise SystemExit("The supplied reviewed source freeze does not match")
    manifest = json.loads(freeze.read_text())
    for entry in manifest["entries"]:
        data = (repo / entry["path"]).read_bytes()
        if len(data) != entry["bytes"] or hashlib.sha256(data).hexdigest() != entry["sha256"]:
            raise SystemExit("Reviewed source changed: " + entry["path"])

    result_directory = Path(args.output).resolve()
    result_directory.mkdir(parents=True, exist_ok=False)  # Preserve the published receipts.

    modules = [
        "test_meapi_interface", "test_meapi_interface_http", "test_meapi_interface_lifecycle",
        "test_meapi_kvm", "test_meapi_kvm_pad", "test_meapi_kvm_power", "test_meapi_window",
        "test_meapi_reconnect", "test_meapi_gateway", "test_meapi_http",
        "test_meapi_browser_control", "test_meapi_browser_power", "test_meapi_ws",
    ]
    command = [sys.executable, "-m", "unittest", "-v", *modules]
    env = os.environ.copy()
    env["PYTHONPATH"] = os.pathsep.join((str(repo / "tests"), str(repo / "tools/exoboot")))
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    try:
        websockets = importlib.metadata.version("websockets")
    except importlib.metadata.PackageNotFoundError:
        websockets = None
    start = time.monotonic()
    started = datetime.datetime.now(datetime.timezone.utc).isoformat()
    timed_out = False
    with (result_directory / "host-regressions.log").open("wb") as log:
        try:
            completed = subprocess.run(command, cwd=repo, env=env, stdout=log,
                                       stderr=subprocess.STDOUT, timeout=180, check=False)
            returncode = completed.returncode
        except subprocess.TimeoutExpired:
            timed_out = True
            returncode = None
    output = (result_directory / "host-regressions.log").read_text(errors="replace")
    count = re.search(r"^Ran (\d+) tests? in [0-9.]+s$", output, re.MULTILINE)
    skip = re.search(r"^OK \(skipped=(\d+)\)$", output, re.MULTILINE)
    receipt = {
        "scope": "synthetic in-memory clients and ephemeral loopback servers only",
        "started_utc": started,
        "elapsed_seconds": round(time.monotonic() - start, 6),
        "reviewed_freeze_sha256": digest,
        "python_version": sys.version,
        "optional_websockets_version": websockets,
        "modules": modules,
        "command": ["python", "-m", "unittest", "-v", *modules],
        "exit_code": returncode,
        "timed_out": timed_out,
        "tests_run": int(count.group(1)) if count else None,
        "skipped": int(skip.group(1)) if skip else 0 if returncode == 0 else None,
        "complete_log_sha256": hashlib.sha256((result_directory / "host-regressions.log").read_bytes()).hexdigest(),
        "compiled_cpp_or_firmware": False,
        "physical_device_requests": False,
    }
    (result_directory / "host-regressions.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))
    return 124 if timed_out else returncode


if __name__ == "__main__":
    raise SystemExit(main())
