#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Add the stock display manager to an isolated copy of the installed desktop.

APT uses the already authenticated original Ubuntu indexes and keys. No host
services or mounts are used. A normal local autologin configuration selects the
original Plasma Wayland session for a private software test; no guest binaries
or package sources are patched. The original installed tree stays unchanged.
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
PACKAGES = ["sddm", "xserver-xorg-core", "xserver-xorg-input-libinput"]
POLICY = b'#!/bin/sh\nprintf "%s\\n" "$*" >> /run/p1-service-start-denials.log\nexit 101\n'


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
    parser.add_argument("--installation", type=Path, required=True)
    parser.add_argument("--completion-receipt", type=Path, required=True)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    original = args.installation.resolve() / "rootfs"
    completed = json.loads(args.completion_receipt.read_text())
    if (completed.get("status") != "STOCK_DESKTOP_ROOTFS_INSTALLED"
            or completed.get("rootfs") != str(original)
            or sha(original / "var/lib/dpkg/status") != completed["installed_dpkg_status_sha256"]
            or sha(original / "boot" / ("vmlinuz-" + KERNEL)) != KERNEL_SHA):
        raise SystemExit("Expected an unchanged, completed stock desktop installation")
    if os.geteuid() or platform.machine() != "x86_64" or shutil.disk_usage(args.output.parent).free < 5 * 1024**3:
        raise SystemExit("Native x86-64 root and space for an isolated copy required")
    args.output.mkdir()
    root = args.output.resolve() / "rootfs"
    record = {"schema": "p1-stock-ubuntu-session-preparation-v1", "start_utc": utc(),
              "recipe_sha256": sha(Path(__file__)), "source_rootfs": str(original),
              "source_completion_sha256": sha(args.completion_receipt), "rootfs": str(root),
              "requested_packages": PACKAGES, "steps": [], "configuration": [],
              "host_mounts": [], "physical_execution": False, "skrillex_execution": False,
              "guest_source_patches": [], "qualification": "Preparation only; no graphical acceptance yet"}

    def save():
        (args.output / "result.json").write_text(json.dumps(record, indent=2) + "\n")

    def preexec():
        os.chroot(root)
        os.chdir("/")

    def command(argv, timeout=600, inside=True):
        index, begin = len(record["steps"]), time.monotonic()
        stdout, stderr = f"step-{index:02d}.stdout", f"step-{index:02d}.stderr"
        timed_out = False
        env = {"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", "LC_ALL": "C",
               "DEBIAN_FRONTEND": "noninteractive"} if inside else None
        with (args.output / stdout).open("xb") as out, (args.output / stderr).open("xb") as err:
            child = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                     preexec_fn=preexec if inside else None,
                                     env=env, start_new_session=True)
            try:
                result = child.wait(timeout)
            except subprocess.TimeoutExpired:
                timed_out = True
                os.killpg(child.pid, signal.SIGTERM)
                try:
                    result = child.wait(5)
                except subprocess.TimeoutExpired:
                    os.killpg(child.pid, signal.SIGKILL)
                    result = child.wait()
        record["steps"].append({"argv": argv, "inside_chroot": inside, "pid": child.pid,
                                "exit_code": result, "timeout": timed_out,
                                "elapsed_seconds": time.monotonic() - begin,
                                "stdout": stdout, "stderr": stderr,
                                "stdout_sha256": sha(args.output / stdout),
                                "stderr_sha256": sha(args.output / stderr)})
        save()
        if result or timed_out:
            raise RuntimeError(f"Stock session preparation failed at step {index}")

    policy = root / "usr/sbin/policy-rc.d"
    created_policy = False
    try:
        command(["/usr/bin/cp", "-a", "--reflink=auto", str(original), str(root)], inside=False)
        if policy.exists() or policy.is_symlink():
            raise RuntimeError("Unexpected existing service-start policy")
        policy.write_bytes(POLICY)
        policy.chmod(0o755)
        created_policy = True
        record["temporary_service_policy_sha256"] = sha(policy)
        command(["/usr/bin/apt-get", "--download-only", "--yes", "--no-install-recommends",
                 "install", *PACKAGES])
        retained = args.output / "packages"
        retained.mkdir()
        record["additional_packages"] = []
        cache = root / "var/cache/apt/archives"
        for file in sorted(cache.glob("*.deb")):
            os.link(file, retained / file.name)
            record["additional_packages"].append({"file": file.name, "bytes": file.stat().st_size,
                                                   "sha256": sha(file)})
        indices = root / "var/lib/apt/lists"
        record["original_index_files"] = [{"file": f.name, "bytes": f.stat().st_size, "sha256": sha(f)}
                                          for f in sorted(indices.iterdir()) if f.is_file()]
        retained_indices = args.output / "indices"
        retained_indices.mkdir()
        for file in indices.iterdir():
            if file.is_file():
                os.link(file, retained_indices / file.name)
        save()
        command(["/usr/bin/apt-get", "--no-download", "--yes", "--no-install-recommends",
                 "install", *PACKAGES], timeout=900)
        if not (root / "usr/share/wayland-sessions/plasmawayland.desktop").is_file():
            raise RuntimeError("Original Plasma Wayland session descriptor missing")
        command(["/usr/sbin/useradd", "--create-home", "--user-group", "--uid", "1000",
                 "--shell", "/bin/bash", "--groups", "video,render,input", "p1"], timeout=60)
        config = root / "etc/sddm.conf.d/10-p1-software-control.conf"
        config.parent.mkdir(parents=True, exist_ok=True)
        text = "[Autologin]\nUser=p1\nSession=plasmawayland.desktop\nRelogin=false\n"
        with config.open("x") as f:
            f.write(text)
        record["configuration"].append({"path": str(config.relative_to(root)), "content": text,
                                         "sha256": sha(config)})
        command(["/usr/bin/systemctl", "enable", "sddm.service"], timeout=60)
        command(["/usr/bin/systemctl", "set-default", "graphical.target"], timeout=60)
        command(["/usr/bin/dpkg", "--audit"], timeout=60)
        command(["/usr/bin/dpkg-query", "--show", "--showformat=${binary:Package}\t${Version}\t${db:Status-Abbrev}\n"], timeout=60)
        command(["/usr/bin/dpkg", "--verify"], timeout=120)
        if sha(root / "boot" / ("vmlinuz-" + KERNEL)) != KERNEL_SHA:
            raise RuntimeError("Original kernel changed")
        if sha(original / "var/lib/dpkg/status") != completed["installed_dpkg_status_sha256"]:
            raise RuntimeError("Source installation changed")
        record["source_dpkg_state_unchanged"] = True
        record["installed_kernel_sha256"] = KERNEL_SHA
        initrd = root / "boot" / ("initrd.img-" + KERNEL)
        record["stock_tools_generated_initrd"] = {"bytes": initrd.stat().st_size, "sha256": sha(initrd)}
        record["installed_dpkg_status_sha256"] = sha(root / "var/lib/dpkg/status")
        record["processes_remaining_inside_root"] = []
        for proc in Path("/proc").iterdir():
            if not proc.name.isdigit():
                continue
            try:
                if (proc / "root").resolve(strict=True) == root:
                    record["processes_remaining_inside_root"].append(int(proc.name))
            except (OSError, RuntimeError):
                pass
        if record["processes_remaining_inside_root"]:
            raise RuntimeError("Unexpected process remains in preparation chroot")
        for file in cache.glob("*.deb"):
            file.unlink()
        record["status"] = "STOCK_DESKTOP_ROOTFS_INSTALLED"
    except Exception as error:
        record["status"] = "FAILED"
        record["error"] = repr(error)
    finally:
        if created_policy:
            if policy.is_file() and not policy.is_symlink() and sha(policy) == hashlib.sha256(POLICY).hexdigest():
                policy.unlink()
                record["temporary_service_policy_removed"] = True
            else:
                record["status"] = "FAILED"
                record["error"] = "Temporary service policy changed; retained for review"
        denied = root / "run/p1-service-start-denials.log"
        if denied.exists():
            shutil.copyfile(denied, args.output / "service-start-denials.log")
            denied.unlink()
        record["end_utc"] = utc()
        save()
    print(json.dumps({k: v for k, v in record.items() if k not in ["additional_packages", "original_index_files"]}, indent=2))
    return 0 if record["status"] == "STOCK_DESKTOP_ROOTFS_INSTALLED" else 1


if __name__ == "__main__":
    raise SystemExit(main())
