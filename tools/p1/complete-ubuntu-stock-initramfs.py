#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Complete an already installed stock Ubuntu tree with stock initramfs-tools.

This records a separate receipt and preserves the initial installation receipt.
It exists for the first image, whose explicit --no-install-recommends package
set omitted initramfs-tools (a kernel recommendation, not a dependency).
Future installs request this package directly in install-ubuntu-stock-rootfs.py.
No package source, kernel, module, or initramfs hook is changed.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import signal
import subprocess
import time

KERNEL = "6.8.0-151-generic"
KERNEL_SHA = "fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"
POLICY = b"#!/bin/sh\nprintf '%s\\n' \"$*\" >> /run/p1-service-start-denials.log\nexit 101\n"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--installation", type=Path, required=True)
    parser.add_argument("--installed-tools-receipt", type=Path,
                        help="Continue the recorded successful tool installation whose initrd listing failed")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    root = args.installation.resolve() / "rootfs"
    previous_path = args.installation / "result.json"
    previous = json.loads(previous_path.read_text())
    if os.geteuid() != 0 or platform.machine() != "x86_64":
        raise SystemExit("Native x86-64 root is required")
    if previous.get("status") != "FAILED" or previous.get("error") != "FileNotFoundError(2, 'No such file or directory')":
        raise SystemExit("This recovery applies only to the recorded missing-initrd outcome")
    if len(previous.get("steps", [])) != 6 or any(s["exit_code"] or s["timeout"] for s in previous["steps"]):
        raise SystemExit("Prior stock installation/audit commands did not all succeed")
    kernel = root / "boot" / ("vmlinuz-" + KERNEL)
    initrd = root / "boot" / ("initrd.img-" + KERNEL)
    if sha(kernel) != KERNEL_SHA or initrd.exists():
        raise SystemExit("Original kernel changed, or initrd already exists")
    tools_receipt = None
    if args.installed_tools_receipt:
        tools_receipt = json.loads(args.installed_tools_receipt.read_text())
        steps = tools_receipt.get("steps", [])
        if (tools_receipt.get("rootfs") != str(root) or tools_receipt.get("status") != "FAILED"
                or tools_receipt.get("error") != "RuntimeError('Stock command failed at step 5')"
                or len(steps) != 6 or any(s["exit_code"] or s["timeout"] for s in steps[:5])
                or steps[5]["argv"] != ["/usr/bin/lsinitramfs", "/boot/initrd.img-" + KERNEL]
                or steps[5]["exit_code"] != 2):
            raise SystemExit("Supplied completion receipt is not the expected missing-initrd listing failure")
    args.output.mkdir()
    record = {"schema": "p1-stock-ubuntu-initramfs-completion-v1", "start_utc": utc(),
              "recipe_sha256": sha(Path(__file__)), "rootfs": str(root),
              "previous_receipt": str(previous_path), "previous_receipt_sha256": sha(previous_path),
              "native_host_architecture": platform.machine(), "guest_execution": False,
              "skrillex_execution": False, "physical_execution": False, "host_mounts": [],
              "requested_packages": ["initramfs-tools"], "steps": []}
    if tools_receipt is not None:
        record["installed_tools_receipt"] = str(args.installed_tools_receipt)
        record["installed_tools_receipt_sha256"] = sha(args.installed_tools_receipt)

    def save():
        (args.output / "result.json").write_text(json.dumps(record, indent=2) + "\n")

    def preexec():
        os.chroot(root)
        os.chdir("/")

    def command(argv, timeout):
        index, begin = len(record["steps"]), time.monotonic()
        stdout, stderr = f"step-{index:02d}.stdout", f"step-{index:02d}.stderr"
        env = {"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", "HOME": "/root", "LC_ALL": "C",
               "DEBIAN_FRONTEND": "noninteractive"}
        timed_out = False
        with (args.output / stdout).open("xb") as out, (args.output / stderr).open("xb") as err:
            child = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                     preexec_fn=preexec, env=env, start_new_session=True)
            try:
                result = child.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                timed_out = True
                os.killpg(child.pid, signal.SIGTERM)
                try:
                    result = child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    os.killpg(child.pid, signal.SIGKILL)
                    result = child.wait()
        record["steps"].append({"argv": argv, "pid": child.pid, "exit_code": result,
                                "timeout": timed_out, "elapsed_seconds": time.monotonic() - begin,
                                "stdout": stdout, "stderr": stderr,
                                "stdout_sha256": sha(args.output / stdout),
                                "stderr_sha256": sha(args.output / stderr)})
        save()
        if result or timed_out:
            raise RuntimeError(f"Stock command failed at step {index}")

    policy = root / "usr/sbin/policy-rc.d"
    created_policy = False
    try:
        if policy.exists() or policy.is_symlink():
            raise RuntimeError("Unexpected existing service policy")
        with policy.open("xb") as f:
            f.write(POLICY)
        policy.chmod(0o755)
        created_policy = True
        record["temporary_service_policy_sha256"] = sha(policy)
        cache = root / "var/cache/apt/archives"
        if tools_receipt is None:
            command(["/usr/bin/apt-get", "--download-only", "--yes", "--no-install-recommends",
                     "install", "initramfs-tools"], 600)
            retained = args.output / "packages"
            retained.mkdir()
            existing_names = {p["file"] for p in previous["packages"]}
            record["additional_packages"] = []
            for path in sorted(cache.glob("*.deb")):
                if path.name in existing_names:
                    continue
                os.link(path, retained / path.name)
                record["additional_packages"].append({"file": path.name, "bytes": path.stat().st_size, "sha256": sha(path)})
            save()
            command(["/usr/bin/apt-get", "--no-download", "--yes", "--no-install-recommends",
                     "install", "initramfs-tools"], 900)
        # Installing initramfs-tools after a kernel does not create its first
        # image: its trigger updates registered images only. Use its normal
        # explicit create operation; no hook or initramfs content is patched.
        command(["/usr/sbin/update-initramfs", "-c", "-k", KERNEL], 900)
        command(["/usr/bin/dpkg", "--audit"], 60)
        command(["/usr/bin/dpkg-query", "--show", "--showformat=${binary:Package}\t${Version}\t${db:Status-Abbrev}\n"], 60)
        command(["/usr/bin/dpkg", "--verify"], 120)
        command(["/usr/bin/lsinitramfs", str(Path("/boot") / initrd.name)], 60)
        if sha(kernel) != KERNEL_SHA:
            raise RuntimeError("Installed original kernel changed")
        record["installed_kernel_sha256"] = sha(kernel)
        record["stock_tools_generated_initrd"] = {"bytes": initrd.stat().st_size, "sha256": sha(initrd)}
        record["installed_dpkg_status_sha256"] = sha(root / "var/lib/dpkg/status")
        # Original input cache and retained archives remain untouched.
        for package in cache.glob("*.deb"):
            package.unlink()
        record["status"] = "STOCK_DESKTOP_ROOTFS_INSTALLED"
    except Exception as error:
        record["status"] = "FAILED"
        record["error"] = repr(error)
    finally:
        if created_policy:
            if not policy.is_file() or policy.is_symlink() or sha(policy) != hashlib.sha256(POLICY).hexdigest():
                record["status"] = "FAILED"
                record["error"] = "Temporary service policy unexpectedly changed; left for review"
            else:
                policy.unlink()
                record["temporary_service_policy_removed"] = True
        denied = root / "run/p1-service-start-denials.log"
        if denied.exists():
            shutil.copyfile(denied, args.output / "service-start-denials.log")
            record["service_start_denials_sha256"] = sha(denied)
            denied.unlink()
        record["end_utc"] = utc()
        save()
    print(json.dumps({k: v for k, v in record.items() if k != "additional_packages"}, indent=2), flush=True)
    return 0 if record["status"] == "STOCK_DESKTOP_ROOTFS_INSTALLED" else 1


if __name__ == "__main__":
    raise SystemExit(main())
