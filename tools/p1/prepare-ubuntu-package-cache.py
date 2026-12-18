#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare stock signed Ubuntu packages in a fresh native-host chroot.

No package is installed, no service is started and no host mount is performed.
The original distribution APT, gpgv, keyring and repository configuration are
used. This is artifact preparation on a native x86-64 host, not guest execution.
"""
import argparse
import datetime
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import platform
import shutil
import signal
import stat
import subprocess
import time

PACKAGES = ["systemd-sysv", "udev", "dbus-user-session", "libnss-systemd", "libpam-systemd",
            "ca-certificates", "curl", "iproute2", "iputils-ping", "kmod",
            "kde-plasma-desktop", "plasma-workspace-wayland", "konsole", "dolphin",
            "mesa-utils", "libgl1-mesa-dri"]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rootfs", type=Path, required=True)
    parser.add_argument("--resolver", type=Path, default=Path("/etc/resolv.conf"))
    parser.add_argument("--checksum-signature", type=Path, required=True)
    parser.add_argument("--checksums", type=Path, required=True)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if os.geteuid() != 0 or platform.machine() != "x86_64":
        raise SystemExit("Native x86-64 root is required for this isolated package preparation")
    if shutil.disk_usage(args.output.parent).free < 4 * 1024**3:
        raise SystemExit("Insufficient space for isolated official package cache")
    spec = importlib.util.spec_from_file_location("ubuntu_packer", Path(__file__).with_name("make-ubuntu-rootfs.py"))
    packer = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(packer)
    archive = args.rootfs.read_bytes()
    if hashlib.sha256(archive).hexdigest() != packer.ROOTFS_SHA:
        raise SystemExit("Original Ubuntu Base hash differs from the accepted input")
    tree = packer.read_distribution(archive)
    args.output.mkdir()
    root = args.output.resolve() / "rootfs"
    root.mkdir()
    # The host may use umask 077. A chroot root must be traversable by the
    # distribution's ordinary _apt sandbox user, like a normal filesystem root.
    root.chmod(0o755)
    record = {"schema": "p1-stock-ubuntu-package-preparation-v1", "start_utc": utc(),
              "recipe_sha256": sha(Path(__file__)), "source_rootfs_sha256": packer.ROOTFS_SHA,
              "native_host_architecture": platform.machine(), "guest_execution": False,
              "skrillex_execution": False, "physical_execution": False, "host_mounts": [],
              "package_installation": False, "requested_packages": PACKAGES, "steps": []}

    def save():
        (args.output / "result.json").write_text(json.dumps(record, indent=2) + "\n")

    def in_root():
        os.chroot(root)
        os.chdir("/")

    def command(argv, timeout, *, required=True):
        index = len(record["steps"])
        begin = time.monotonic()
        stdout, stderr = f"step-{index:02d}.stdout", f"step-{index:02d}.stderr"
        env = {"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", "HOME": "/root", "LC_ALL": "C",
               "DEBIAN_FRONTEND": "noninteractive"}
        timed_out = False
        with (args.output / stdout).open("xb") as out, (args.output / stderr).open("xb") as err:
            child = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                     preexec_fn=in_root, env=env, start_new_session=True)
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
        record["steps"].append({"argv": argv, "exit_code": result, "timeout": timed_out,
                                "elapsed_seconds": time.monotonic() - begin,
                                "stdout": stdout, "stderr": stderr,
                                "stdout_sha256": sha(args.output / stdout),
                                "stderr_sha256": sha(args.output / stderr)})
        save()
        if required and (result or timed_out):
            raise RuntimeError(f"Original distribution command failed at step {index}")
        return result if not timed_out else 124

    try:
        # All archive parents were validated as actual directories. Create
        # symlinks last, so no archive-supplied link can redirect a host write.
        for name, e in sorted(tree.items()):
            if stat.S_ISDIR(e["mode"]):
                (root / name).mkdir(mode=0o700)
        for name, e in tree.items():
            if stat.S_ISREG(e["mode"]) and "hardlink_root" not in e:
                with (root / name).open("xb") as f:
                    f.write(e["data"])
        for name, e in tree.items():
            if "hardlink_root" in e:
                os.link(root / e["hardlink_root"], root / name)
            elif stat.S_ISLNK(e["mode"]):
                os.symlink(e["data"].decode(), root / name)
        for name, e in sorted(tree.items(), reverse=True):
            path = root / name
            os.chown(path, e["uid"], e["gid"], follow_symlinks=False)
            if not stat.S_ISLNK(e["mode"]):
                os.chmod(path, e["mode"] & 0o7777)
            os.utime(path, (e["mtime"], e["mtime"]), follow_symlinks=False)
        record["original_members_materialized"] = len(tree)
        record["original_dpkg_status_sha256"] = sha(root / "var/lib/dpkg/status")
        record["original_apt_sources_sha256"] = sha(root / "etc/apt/sources.list.d/ubuntu.sources")
        resolver = root / "etc/resolv.conf"
        if resolver.is_symlink():
            raise RuntimeError("Refuse to replace an unexpected resolver symlink")
        record["resolver_before_sha256"] = sha(resolver) if resolver.exists() else None
        resolver.write_bytes(args.resolver.read_bytes())
        record["resolver_after_sha256"] = sha(resolver)
        # Standard pseudo devices, confined to this fresh chroot. No host
        # filesystem is mounted and no physical device is opened.
        for name, minor in (("null", 3), ("zero", 5), ("random", 8), ("urandom", 9)):
            os.mknod(root / "dev" / name, stat.S_IFCHR | 0o666, os.makedev(1, minor))
            os.chmod(root / "dev" / name, 0o666)
        verification = root / "run/p1-input-verification"
        verification.mkdir()
        shutil.copyfile(args.checksum_signature, verification / "SHA256SUMS.gpg")
        shutil.copyfile(args.checksums, verification / "SHA256SUMS")
        record["rootfs_checksum_signature_verified"] = command(
            ["/usr/bin/gpgv", "--keyring", "/usr/share/keyrings/ubuntu-archive-keyring.gpg",
             "/run/p1-input-verification/SHA256SUMS.gpg", "/run/p1-input-verification/SHA256SUMS"],
            30) == 0
        command(["/usr/bin/apt-get", "update"], 600)
        command(["/usr/bin/apt-get", "--download-only", "--yes", "--no-install-recommends",
                 "install", *PACKAGES], 1800)
        record["downloaded_packages"] = [{"file": p.name, "bytes": p.stat().st_size, "sha256": sha(p)}
                                          for p in sorted((root / "var/cache/apt/archives").glob("*.deb"))]
        record["dpkg_status_unchanged"] = sha(root / "var/lib/dpkg/status") == record["original_dpkg_status_sha256"]
        record["apt_sources_unchanged"] = sha(root / "etc/apt/sources.list.d/ubuntu.sources") == record["original_apt_sources_sha256"]
        if not record["dpkg_status_unchanged"] or not record["apt_sources_unchanged"]:
            raise RuntimeError("Unexpected package installation or repository configuration change")
        record["status"] = "SIGNED_STOCK_PACKAGE_DOWNLOAD_PASS"
    except Exception as error:
        record["status"] = "FAILED"
        record["error"] = repr(error)
    record["end_utc"] = utc()
    save()
    print(json.dumps({k: v for k, v in record.items() if k != "downloaded_packages"}, indent=2), flush=True)
    return 0 if record["status"] == "SIGNED_STOCK_PACKAGE_DOWNLOAD_PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
