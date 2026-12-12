#!/usr/bin/env python3
"""Create a deterministic, non-flashing Exoboot SD test overlay from CI output."""
import argparse
import hashlib
import io
import re
import zipfile
from pathlib import Path

LIMIT = 16 * 1024 * 1024
REQUIRED = {"hekate.bin", "nyx.bin", "hekate_unc.bin", "libsys_lp0.bso",
            "libsys_minerva.bso", "module_sample.bso"}
INSTALL = {"hekate.bin": "exoboot-payload.bin",
           "nyx.bin": "bootloader/sys/exoboot-nyx.bin"}

def sha(data):
    return hashlib.sha256(data).hexdigest()

def package(raw, expected, revision, *, ci_artifact_sha256=None):
    if not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise ValueError("full commit SHA required")
    if len(raw) > LIMIT or sha(raw) != expected.lower():
        raise ValueError("artifact size or SHA-256 mismatch")
    artifact_line = ""
    if ci_artifact_sha256 is not None:
        digest = ci_artifact_sha256.lower().removeprefix("sha256:")
        if not re.fullmatch(r"[0-9a-f]{64}", digest):
            raise ValueError("invalid CI firmware artifact SHA-256")
        artifact_line = f"CI firmware artifact SHA-256 (from upload): {digest}\n"
    files = {}
    with zipfile.ZipFile(io.BytesIO(raw)) as src:
        items = src.infolist()
        if len(items) != len(REQUIRED) or {i.filename for i in items} != REQUIRED:
            raise ValueError("unexpected or duplicate firmware members")
        if sum(i.file_size for i in items) > LIMIT:
            raise ValueError("expanded artifact exceeds limit")
        for item in items:
            if item.is_dir() or not item.file_size:
                raise ValueError("empty firmware member")
            data = src.read(item)
            if item.filename in INSTALL:
                files[INSTALL[item.filename]] = data
    files["README.txt"] = (
        "EXOBOOT experimental test overlay\n"
        f"Source commit: {revision}\n"
        f"Packaging input ZIP SHA-256: {expected.lower()}\n"
        f"{artifact_line}\n"
        "Requires a working SD installation with compatible existing modules/resources.\n"
        "Back up the SD card first. Copy only bootloader/sys/exoboot-nyx.bin.\n"
        "Inject exoboot-payload.bin using your existing compatible payload method.\n"
        "Hold VOL- for the menu. Do not flash the modchip or replace stock update.bin.\n"
        "Existing exoboot-update.bin may select a different Exoboot revision;\n"
        "temporarily move it aside on a test SD if needed.\n"
        "Test display, controls and read-only diagnostics before any storage writes.\n"
        "This is not a complete installation or proof of hardware compatibility.\n"
    ).encode()
    files["SHA256SUMS.txt"] = "".join(
        f"{sha(data)}  {name}\n" for name, data in sorted(files.items())
    ).encode()
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as dst:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            dst.writestr(info, data, compresslevel=9)
    return out.getvalue()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("artifact", type=Path)
    p.add_argument("--sha256", required=True)
    p.add_argument("--revision", required=True)
    p.add_argument("--ci-artifact-sha256", help="GitHub artifact upload digest (optional)")
    p.add_argument("--output", required=True, type=Path)
    args = p.parse_args()
    if args.artifact.stat().st_size > LIMIT:
        p.error("artifact too large")
    try:
        data = package(args.artifact.read_bytes(), args.sha256, args.revision,
                       ci_artifact_sha256=args.ci_artifact_sha256)
        with args.output.open("xb") as f:
            f.write(data)
    except (ValueError, OSError, zipfile.BadZipFile) as e:
        p.error(str(e))
    print(sha(data), args.output)

if __name__ == "__main__":
    main()
