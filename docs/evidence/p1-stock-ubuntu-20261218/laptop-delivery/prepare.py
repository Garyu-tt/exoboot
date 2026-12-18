#!/usr/bin/env python3
"""Seal an unchanged stock desktop image for direct SFTP delivery."""
import datetime
import gzip
import hashlib
import json
import os
from pathlib import Path
import stat
import time

BASE = Path("/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-session-disk-01")
RAW_BYTES = 3221225472
RAW_SHA = "32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202"
KERNEL_SHA = "fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be"
INITRD_SHA = "6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863"
CHUNK = 1024 * 1024

def identity(st):
    return {key: getattr(st, key) for key in
            ("st_dev", "st_ino", "st_mode", "st_size", "st_mtime_ns", "st_ctime_ns")}

def open_source(path):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    stream = os.fdopen(fd, "rb")
    before = identity(os.fstat(fd))
    if not stat.S_ISREG(before["st_mode"]) or identity(path.stat(follow_symlinks=False)) != before:
        stream.close()
        raise RuntimeError("Source is not one stable regular file: " + str(path))
    return stream, before

def unchanged(path, stream, before):
    after = identity(os.fstat(stream.fileno()))
    named = identity(path.stat(follow_symlinks=False))
    if before != after or before != named:
        raise RuntimeError("Source identity changed: " + str(path))
    return after

def digest(path):
    h = hashlib.sha256()
    total = 0
    with path.open("rb") as stream:
        while block := stream.read(CHUNK):
            h.update(block)
            total += len(block)
    return {"name": path.name, "bytes": total, "sha256": h.hexdigest()}

def copy_verified(source, target, expected_size, expected_sha):
    stream, before = open_source(source)
    partial = target.with_name(target.name + ".partial")
    h = hashlib.sha256()
    count = 0
    with stream, partial.open("xb") as output:
        while block := stream.read(CHUNK):
            output.write(block)
            h.update(block)
            count += len(block)
        output.flush()
        os.fsync(output.fileno())
        after = unchanged(source, stream, before)
    if (count, h.hexdigest()) != (expected_size, expected_sha):
        raise RuntimeError("Source size/SHA mismatch: " + str(source))
    if target.exists():
        raise FileExistsError(target)
    partial.rename(target)
    return {"source": str(source), "before": before, "after": after,
            "bytes": count, "sha256": h.hexdigest(), "identity_unchanged": True}

def main():
    work = Path(__file__).resolve().parent
    out = work / "package"
    out.mkdir()
    begin = time.monotonic()
    record = {"schema": "p1-stock-desktop-delivery-v1", "start_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "source_preparation_receipt": str(BASE / "result.json"),
              "source_preparation_receipt_sha256": digest(BASE / "result.json")["sha256"],
              "guest_source_changes": [], "physical_operations": False,
              "compression": {"format": "gzip", "level": 1, "mtime": 0, "filename": ""},
              "raw_image": {"name": "ubuntu-desktop.ext4", "bytes": RAW_BYTES, "sha256": RAW_SHA},
              "source_identities": {}, "artifacts": []}
    source = BASE / "ubuntu-desktop.ext4"
    stream, before = open_source(source)
    if before["st_size"] != RAW_BYTES:
        raise RuntimeError("Unexpected raw size")
    archive = out / "ubuntu-desktop.ext4.gz"
    partial = archive.with_name(archive.name + ".partial")
    h = hashlib.sha256()
    total = 0
    with stream, partial.open("xb") as raw_output:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw_output, compresslevel=1, mtime=0) as compressed:
            while block := stream.read(CHUNK):
                h.update(block)
                total += len(block)
                if total > RAW_BYTES:
                    raise RuntimeError("Raw source exceeded bound")
                compressed.write(block)
        raw_output.flush()
        os.fsync(raw_output.fileno())
        after = unchanged(source, stream, before)
    if (total, h.hexdigest()) != (RAW_BYTES, RAW_SHA):
        raise RuntimeError("Original ext4 size/SHA mismatch")
    if archive.exists():
        raise FileExistsError(archive)
    partial.rename(archive)
    record["source_identities"]["image"] = {"source": str(source), "before": before, "after": after,
        "bytes": total, "sha256": h.hexdigest(), "identity_unchanged": True,
        "hash_and_gzip_same_read_pass": True}
    record["artifacts"].append(digest(archive))
    for key, name, size, sha in [
        ("kernel", "vmlinuz-6.8.0-151-generic", 15128968, KERNEL_SHA),
        ("initrd", "initrd.img-6.8.0-151-generic", 19657493, INITRD_SHA)]:
        record["source_identities"][key] = copy_verified(BASE / "rootfs/boot" / name, out / name, size, sha)
        record["artifacts"].append(digest(out / name))
    instructions = """# Stock Ubuntu KDE delivery — preparation only

The ext4 image is the unchanged original stock-package desktop control image.
Kernel: original Ubuntu 6.8.0-151-generic. Initramfs: generated by the original
distribution package hooks. No guest source was patched for delivery.

The separate QEMU control reached systemd, Plasma Wayland, Konsole, Dolphin and
virtual keyboard input using llvmpipe software rendering. These files establish
prepared inputs, not a physical boot or accelerated KDE acceptance.

Delivery procedure: create a fresh destination directory, send only *.partial
files through the existing pinned SSH/SFTP route, verify the sealed receipt,
every transmitted length/SHA, and the archive before decompression. Expand
with a hard 3,221,225,472-byte bound, verify the raw SHA, then rename each
verified partial into its final name without replacing an existing file.

Raw ext4 SHA-256:
32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202
Kernel SHA-256:
fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be
Generated initramfs SHA-256:
6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863

The pristine delivered ext4 is a control input. Future writable guest runs
must use an independently identified copy. Physical storage placement and boot
are a separate operator step; this delivery never opens COM3 or writes SD/slots.
See delivery-receipt.json, receiver-result.json and supervisor logs for exact
identities and completed transport/verification status.
"""
    with (out / "README.md").open("x", encoding="utf-8", newline="\n") as f:
        f.write(instructions)
    record["artifacts"].append(digest(out / "README.md"))
    receiver = work / "receive_windows.py"
    receiver_identity = digest(receiver)
    copy_verified(receiver, out / "receive_windows.py", receiver_identity["bytes"], receiver_identity["sha256"])
    record["artifacts"].append(digest(out / "receive_windows.py"))
    record["elapsed_seconds"] = time.monotonic() - begin
    record["end_utc"] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    record["status"] = "SOURCE_VERIFIED_AND_PACKAGE_SEALED"
    with (out / "delivery-receipt.json").open("x", encoding="utf-8", newline="\n") as f:
        json.dump(record, f, indent=2)
        f.write("\n")
    print(json.dumps({"status": record["status"], "artifacts": record["artifacts"],
                      "receipt": digest(out / "delivery-receipt.json"),
                      "elapsed_seconds": record["elapsed_seconds"]}), flush=True)

if __name__ == "__main__":
    main()
