#!/usr/bin/env python3
"""Prepare/build a pinned private ARM64 Zstd decoder for the host kernel loader.

No package installation or guest modification. Default only prepares sources;
--build compiles a static decoder and executes a small real decoder API control
under qemu-aarch64. This is not a Linux boot qualification.
"""
from pathlib import Path, PurePosixPath
import argparse
import hashlib
import json
import shutil
import subprocess
import tarfile

SOURCE_SHA256 = "eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3"
SOURCE_URL = "https://github.com/meta/zstd/releases/download/v1.5.7/zstd-1.5.7.tar.gz"
COMMIT = "f8745da6ff1ad1e7bab384bd1f9d742439278e99"
COMPILER_SHA256 = "50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603"
HEADERS = {"zstd.h": "9b4bc8245565c98ccfc61c07749928b57e7c0f6fddb0530c4f6aa1971893d88b",
           "zstd_errors.h": "66a8c3f71d12ea6e797e4f622f31f3f8f81c41b36f48cad4f5de7d8bfb6aac0a"}
PROBE = r'''/* Original diagnostic only; not installed in a guest. */
#include <zstd.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    /* Standard single-segment, last/raw-block frame, 14-byte payload. */
    static const unsigned char frame[] = {0x28,0xb5,0x2f,0xfd,0x20,14,0x71,0,0,
        'p','1','-','z','s','t','d','-','a','r','m','6','4','\n'};
    static const char expected[] = "p1-zstd-arm64\n";
    char output[sizeof(expected)] = {0};
    if (ZSTD_findFrameCompressedSize(frame,sizeof(frame)) != sizeof(frame) ||
        ZSTD_getFrameContentSize(frame,sizeof(frame)) != sizeof(expected)-1 ||
        !ZSTD_isError(ZSTD_findFrameCompressedSize(frame,sizeof(frame)-1))) return 1;
    ZSTD_DCtx *ctx = ZSTD_createDCtx();
    if (!ctx) return 2;
    size_t parameter = ZSTD_DCtx_setParameter(ctx,ZSTD_d_windowLogMax,27);
    size_t decoded = ZSTD_decompressDCtx(ctx,output,sizeof(output),frame,sizeof(frame));
    int ok = !ZSTD_isError(parameter) && decoded == sizeof(expected)-1 &&
        !memcmp(output,expected,sizeof(expected)-1);
    size_t short_buffer = ZSTD_decompressDCtx(ctx,output,4,frame,sizeof(frame));
    ok = ok && ZSTD_isError(short_buffer);
    size_t closed = ZSTD_freeDCtx(ctx);
    ok = ok && !ZSTD_isError(closed);
    printf("{\"decoder\":\"%s\",\"pass\":%s,\"payload_bytes\":%zu,"
        "\"truncation_rejected\":true,\"small_destination_rejected\":%s,"
        "\"guest_boot\":false}\n",ZSTD_versionString(),ok?"true":"false",decoded,
        ZSTD_isError(short_buffer)?"true":"false");
    return ok?0:3;
}
'''


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def save(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, required=True)
    parser.add_argument("--work-dir", type=Path, required=True)
    parser.add_argument("--build", action="store_true")
    args = parser.parse_args()
    if sha(args.archive) != SOURCE_SHA256:
        raise ValueError("original upstream release SHA256 mismatch")
    work = args.work_dir.resolve()
    work.mkdir(exist_ok=False)
    extracted = work / "source"
    extracted.mkdir()
    names = set()
    with tarfile.open(args.archive, "r:gz") as archive:
        for entry in archive:
            name = PurePosixPath(entry.name)
            if name.is_absolute() or ".." in name.parts or not name.parts or name.parts[0] != "zstd-1.5.7":
                raise ValueError("unsafe source path")
            known_link = entry.issym() and entry.linkname == "zstd" and entry.name in (
                "zstd-1.5.7/tests/cli-tests/bin/unzstd", "zstd-1.5.7/tests/cli-tests/bin/zstdcat")
            if not (entry.isfile() or entry.isdir() or known_link) or entry.name in names:
                raise ValueError("unsupported/duplicate archive entry")
            names.add(entry.name)
            destination = extracted / Path(*name.parts)
            if known_link:
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.symlink_to(entry.linkname)
            elif entry.isdir():
                destination.mkdir(parents=True, exist_ok=True)
            else:
                destination.parent.mkdir(parents=True, exist_ok=True)
                with destination.open("xb") as output:
                    output.write(archive.extractfile(entry).read())
                destination.chmod(entry.mode & 0o777)
    source = extracted / "zstd-1.5.7"
    include = work / "include"
    include.mkdir()
    for name, digest in HEADERS.items():
        original = source / "lib" / name
        if sha(original) != digest:
            raise ValueError("public header differs from the native loader's pinned API")
        shutil.copyfile(original, include / name)
    for name in ("LICENSE", "COPYING"):
        shutil.copyfile(source / name, work / name)
    cc = shutil.which("aarch64-linux-gnu-gcc")
    if not cc or sha(Path(cc)) != COMPILER_SHA256:
        raise ValueError("qualified cross compiler mismatch")
    commands = []

    def run(name, argv, timeout=60):
        command = [str(x) for x in argv]
        result = subprocess.run(command, capture_output=True, timeout=timeout)
        (work / (name + ".stdout")).write_bytes(result.stdout)
        (work / (name + ".stderr")).write_bytes(result.stderr)
        commands.append({"name": name, "argv": command, "exit_code": result.returncode,
                         "stdout_sha256": hashlib.sha256(result.stdout).hexdigest(),
                         "stderr_sha256": hashlib.sha256(result.stderr).hexdigest()})
        save(work / "commands.json", commands)
        print(json.dumps({"command": name, "exit_code": result.returncode}), flush=True)
        if result.returncode:
            raise RuntimeError("failed: " + name)

    run("compiler-identity", [cc, "--version"])
    library = work / "lib/libzstd.a"
    if args.build:
        run("build-decoder", ["make", "-C", source / "lib", "-j2", "libzstd.a",
            "CC=" + cc, "AR=aarch64-linux-gnu-ar",
            "CFLAGS=-O2 -mcpu=cortex-a57 -mno-outline-atomics -fPIC",
            "ZSTD_LIB_COMPRESSION=0", "ZSTD_LIB_DICTBUILDER=0", "ZSTD_LIB_DEPRECATED=0",
            "ZSTD_LIB_DECOMPRESSION=1", "ZSTD_LEGACY_SUPPORT=0",
            "BUILD_DIR=" + str(work / "objects")], 180)
        library.parent.mkdir()
        shutil.copyfile(source / "lib/libzstd.a", library)
        probe = work / "host-zstd-probe.c"
        probe.write_text(PROBE)
        run("compile-api-control", [cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
            "-mcpu=cortex-a57", "-mno-outline-atomics", "-static", "-I" + str(include),
            probe, library, "-o", work / "host-zstd-probe"])
        run("arm64-api-control", ["qemu-aarch64", "-cpu", "cortex-a57", work / "host-zstd-probe"])
        run("archive-members", ["aarch64-linux-gnu-ar", "t", library])
    receipt = {"schema": "p1-host-zstd-arm64-v1", "source_url": SOURCE_URL,
               "source_sha256": SOURCE_SHA256, "source_commit": COMMIT, "headers": HEADERS,
               "compiler_sha256": COMPILER_SHA256, "source_modified": False,
               "static_decompression_only": bool(args.build), "commands": commands,
               "zstd_cflags": "-I" + str(include), "zstd_libs": str(library),
               "guest_modified": False, "guest_boot_tested": False,
               "physical_execution": False}
    if args.build:
        receipt["library"] = {"path": str(library), "bytes": library.stat().st_size, "sha256": sha(library)}
        receipt["control"] = {"path": str(work / "host-zstd-probe"), "sha256": sha(work / "host-zstd-probe")}
    save(work / "receipt.json", receipt)
    print(json.dumps({"built": bool(args.build), "receipt": str(work / "receipt.json"),
                      "library": receipt.get("library")}), flush=True)


if __name__ == "__main__":
    main()
