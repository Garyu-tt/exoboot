#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a dynamic musl P1 qualification image from pinned, existing inputs.

This is an isolated Linux userspace test input, not a complete distribution.
P0 files and its image are never changed. No downloads or system installation.
"""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import resource
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import time

MUSL_SHA = "a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4"
BUSYBOX_SHA = "993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333"
GCC_SHA = "a23ecab8ff08f09ad8c80602c2c5df7f49e09c25905cb8975902e101bf72635f"
MAKE_SHA = "8a229baf64671988cfb5af43ba3070c6ce7214cf32bcf96155115559d1466fa7"
FLAGS = "-O2 -fno-tree-vectorize -fno-tree-slp-vectorize"
INTERPRETER = "/lib/ld-musl-x86_64.so.1"
IMAGE_NAME = "initramfs-p1-userspace.cpio.gz"
INIT = b"""#!/bin/sh
export PATH=/bin:/usr/bin HOME=/root TERM=vt100 LC_ALL=C
export PS1='skrillex-p1# '
exec </dev/console >/dev/console 2>&1
/bin/busybox mount -t proc proc /proc || echo 'P1:init proc-mount FAIL'
/bin/busybox mount -t sysfs sysfs /sys || echo 'P1:init sysfs-mount FAIL'
/bin/busybox mount -t devpts devpts /dev/pts || echo 'P1:init devpts-mount FAIL'
printf 'P1:init static rescue shell ready; launching dynamic probe.\\n'
/usr/bin/p1-userspace
probe_status=$?
printf 'P1:init probe-exit=%s\\n' "$probe_status"
printf 'P1:init tmpfs/package-manager/network/graphics are separate unqualified gates.\\n'
cd /root || cd /
while :; do
    /bin/busybox setsid /bin/busybox cttyhack /bin/sh -i
    /bin/busybox sleep 1
done
"""


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def identity(path):
    data = path.read_bytes()
    return {"path": str(path), "bytes": len(data), "sha256": sha(data)}


def elf_info(data):
    require(64 <= len(data) <= 16 * 1024**2, "ELF input size outside limits")
    h = struct.unpack_from("<16sHHIQQQIHHHHHH", data)
    ident, kind, machine, version, entry, phoff, _, _, ehsize, phsize, phnum, *_ = h
    require(ident[:7] == b"\x7fELF\x02\x01\x01" and machine == 62 and version == 1,
            "ELF must be little-endian x86-64")
    require(kind in (2, 3) and ehsize == 64 and phsize == 56 and 1 <= phnum <= 128,
            "invalid ELF header")
    require(64 <= phoff <= len(data) and phnum * phsize <= len(data) - phoff,
            "ELF program headers out of bounds")
    interp = None
    dyn = None
    loads = []
    for i in range(phnum):
        typ, flags, offset, addr, _, filesz, memsz, align = struct.unpack_from(
            "<IIQQQQQQ", data, phoff + i * phsize)
        if typ not in (1, 2, 3):
            continue
        require(offset <= len(data) and filesz <= len(data) - offset and filesz <= memsz,
                "ELF segment out of bounds")
        if typ == 1:
            require(memsz <= 64 * 1024**2 and addr < 1 << 47 and memsz <= (1 << 47) - addr,
                    "excessive ELF load")
            require(align <= 64 * 1024**2 and (align < 2 or
                    (not (align & (align - 1)) and addr % align == offset % align)),
                    "invalid ELF alignment")
            loads.append((addr, filesz, memsz, flags, offset))
        elif typ == 3:
            require(interp is None and 1 < filesz <= 256, "invalid PT_INTERP")
            raw = data[offset:offset + filesz]
            require(raw.endswith(b"\0") and b"\0" not in raw[:-1], "invalid interpreter string")
            interp = raw[:-1].decode("ascii")
        elif typ == 2:
            require(dyn is None and 0 < filesz <= 65536 and filesz % 16 == 0,
                    "invalid PT_DYNAMIC")
            dyn = (offset, addr, filesz)
    require(loads and any(flags & 1 and addr <= entry < addr + filesz
            for addr, filesz, _, flags, _ in loads), "entry outside executable segment")
    needed = []
    if dyn:
        offset, addr, size = dyn
        require(any(offset >= loff and offset - loff + size <= filesz and
                addr == laddr + offset - loff for laddr, filesz, _, _, loff in loads),
                "dynamic table outside load mapping")
        tags = []
        for p in range(offset, offset + size, 16):
            tag, value = struct.unpack_from("<qQ", data, p)
            if tag == 0:
                break
            tags.append((tag, value))
        else:
            raise ValueError("dynamic table missing terminator")
        refs = [value for tag, value in tags if tag == 1]
        if refs:
            addresses = [value for tag, value in tags if tag == 5]
            lengths = [value for tag, value in tags if tag == 10]
            require(len(addresses) == len(lengths) == 1, "missing dynamic string table")
            address, length = addresses[0], lengths[0]
            require(0 < length <= 65536, "invalid string table size")
            matches = [loff + address - laddr for laddr, filesz, _, _, loff in loads
                       if laddr <= address and address - laddr + length <= filesz]
            require(len(matches) == 1, "string table outside unique load mapping")
            strings = data[matches[0]:matches[0] + length]
            for ref in refs:
                require(ref < len(strings), "DT_NEEDED outside string table")
                end = strings.find(b"\0", ref)
                require(end > ref, "unterminated DT_NEEDED")
                needed.append(strings[ref:end].decode("ascii"))
    return {"type": "ET_EXEC" if kind == 2 else "ET_DYN", "machine": "x86-64",
            "interpreter": interp, "needed": needed, "entry": hex(entry)}


def pad(data, alignment):
    return data + bytes(-len(data) % alignment)


def newc(name, inode, mode, payload=b"", major=0, minor=0):
    name = name.encode("ascii") + b"\0"
    fields = (inode, mode, 0, 0, 2 if stat.S_ISDIR(mode) else 1, 0, len(payload),
              0, 0, major, minor, len(name), 0)
    return pad(b"070701" + b"".join(f"{v:08x}".encode() for v in fields) + name, 4) + pad(payload, 4)


def make_image(busybox, probe, libc, output):
    require(sha(busybox) == BUSYBOX_SHA, "rescue BusyBox differs from S27")
    binfo, pinfo, linfo = elf_info(busybox), elf_info(probe), elf_info(libc)
    require(not binfo["interpreter"] and not binfo["needed"], "rescue must be static")
    require(pinfo["interpreter"] == INTERPRETER and pinfo["needed"] == ["libc.so"],
            "probe must use the exact packaged loader and libc only")
    require(linfo["type"] == "ET_DYN" and not linfo["interpreter"] and not linfo["needed"],
            "musl loader must be self-contained ET_DYN")
    tree = [(p, 0o40755, b"", 0, 0) for p in
            ("bin", "lib", "dev", "dev/pts", "proc", "sys", "usr", "usr/bin")]
    tree += [("root", 0o40700, b"", 0, 0), ("tmp", 0o41777, b"", 0, 0),
             ("bin/busybox", 0o100755, busybox, 0, 0), ("init", 0o100755, INIT, 0, 0),
             ("lib/libc.so", 0o100755, libc, 0, 0),
             ("lib/ld-musl-x86_64.so.1", 0o120777, b"libc.so", 0, 0),
             ("usr/bin/p1-userspace", 0o100755, probe, 0, 0),
             ("dev/console", 0o20600, b"", 5, 1), ("dev/null", 0o20666, b"", 1, 3),
             ("dev/tty", 0o20666, b"", 5, 0), ("dev/ttyS0", 0o20600, b"", 4, 64)]
    tree += [("bin/" + p, 0o120777, b"busybox", 0, 0)
             for p in ("cat", "cttyhack", "echo", "ls", "mkdir", "mount", "printf", "pwd",
                       "setsid", "sh", "sleep", "uname")]
    tree.sort(key=lambda e: e[0])
    archive = b"".join(newc(name, i, mode, data, major, minor)
        for i, (name, mode, data, major, minor) in enumerate(tree, 1))
    archive = pad(archive + newc("TRAILER!!!", 0, 0), 512)
    stream = io.BytesIO()
    with gzip.GzipFile(filename="", fileobj=stream, mode="wb", mtime=0, compresslevel=9) as f:
        f.write(archive)
    output.mkdir()
    image = stream.getvalue()
    (output / IMAGE_NAME).write_bytes(image)
    manifest = {"schema": "p1-dynamic-userspace-image-v1", "physical_execution": False,
        "guest_execution": False, "full_distribution": False,
        "image": {"name": IMAGE_NAME, "bytes": len(image), "sha256": sha(image)},
        "archive": {"bytes": len(archive), "sha256": sha(archive)},
        "elf": {"rescue_busybox": binfo, "probe": pinfo, "libc": linfo},
        "entries": [{"name": n, "mode": f"{m:06o}", "bytes": len(d), "sha256": sha(d),
                     "major": ma, "minor": mi} for n, m, d, ma, mi in tree]}
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    return tree, manifest


def limits():
    resource.setrlimit(resource.RLIMIT_AS, (3 * 1024**3, 3 * 1024**3))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    os.nice(10)


def build(args):
    for key in ("musl_archive", "busybox", "cc", "make", "host_deps", "probe_source"):
        setattr(args, key, getattr(args, key).resolve(strict=True))
    chroot = Path(shutil.which("chroot") or "/usr/sbin/chroot").resolve(strict=True)
    output = args.output.absolute()
    require(not output.exists() and not output.is_symlink(), "output must be new")
    require(1 <= args.jobs <= 2, "jobs must be 1 or 2")
    require(identity(args.musl_archive)["sha256"] == MUSL_SHA, "musl archive mismatch")
    require(identity(args.busybox)["sha256"] == BUSYBOX_SHA, "S27 rescue BusyBox mismatch")
    require(identity(args.make)["sha256"] == MAKE_SHA, "make mismatch")
    gcc = args.host_deps / "usr/bin/x86_64-linux-gnu-gcc-14"
    require(identity(gcc)["sha256"] == GCC_SHA, "GCC mismatch")
    output.mkdir()
    env = os.environ.copy()
    env.update(PATH=str(args.make.parent) + ":" + str(args.host_deps / "usr/bin") + ":/usr/bin:/bin",
        LD_LIBRARY_PATH=str(args.host_deps / "usr/lib/x86_64-linux-gnu"),
        SOURCE_DATE_EPOCH="1735689600", LC_ALL="C")
    for key in ("CFLAGS", "CPPFLAGS", "LDFLAGS", "CXXFLAGS", "MAKEFLAGS", "CC", "HOSTCC", "CROSS_COMPILE"):
        env.pop(key, None)
    record = {"schema": "p1-dynamic-userspace-build-v1", "result": "RUNNING", "steps": [],
        "physical_execution": False, "guest_execution": False, "system_install": False,
        "network_download": False, "flags": FLAGS,
        "inputs": {key: identity(getattr(args, key)) for key in
                   ("musl_archive", "busybox", "cc", "make", "probe_source")},
        "compiler": identity(gcc), "chroot": identity(chroot), "recipe": identity(Path(__file__)),
        "environment": {key: env[key] for key in ("PATH", "LD_LIBRARY_PATH", "SOURCE_DATE_EPOCH", "LC_ALL")}}
    start = time.monotonic()

    def run(name, command, cwd, timeout=180):
        command = [str(x) for x in command]
        log = output / (name + ".log")
        step_start = time.monotonic()
        with log.open("xb") as f:
            process = subprocess.run(command, cwd=cwd, env=env, stdin=subprocess.DEVNULL,
                stdout=f, stderr=subprocess.STDOUT, preexec_fn=limits, timeout=timeout)
        record["steps"].append({"name": name, "command": command, "cwd": str(cwd),
            "exit_code": process.returncode, "seconds": round(time.monotonic() - step_start, 3),
            "log": identity(log)})
        require(process.returncode == 0, name + " failed")

    try:
        source = output / "sources"
        source.mkdir()
        with tarfile.open(args.musl_archive) as tar:
            require(all(Path(m.name).parts[0] == "musl-1.2.5" for m in tar), "musl source layout")
            tar.extractall(source, filter="data")
        musl = source / "musl-1.2.5"
        prefix = output / "musl-prefix"
        run("musl-configure", ["./configure", "--prefix=" + str(prefix),
            "--syslibdir=" + str(prefix / "lib"), "--enable-shared", "--enable-wrapper=gcc",
            "CC=" + str(args.cc), "CFLAGS=" + FLAGS], musl, 60)
        run("musl-build", [args.make, "-j" + str(args.jobs)], musl)
        run("musl-stage", [args.make, "install"], musl, 60)
        probe = output / "p1-userspace"
        run("probe-build", [prefix / "bin/musl-gcc", *FLAGS.split(), "-std=c11", "-Wall", "-Wextra",
            "-Werror", "-pthread", "-Wl,--dynamic-linker=" + INTERPRETER,
            "-o", probe, args.probe_source], output, 60)
        libc = prefix / "lib/libc.so"
        run("probe-readelf", [args.host_deps / "usr/bin/readelf", "-h", "-l", "-d", probe], output, 20)
        tree, manifest = make_image(args.busybox.read_bytes(), probe.read_bytes(), libc.read_bytes(), output / "initramfs")
        record["outputs"] = {"probe": identity(probe), "libc": identity(libc),
            "image": identity(output / "initramfs" / IMAGE_NAME),
            "manifest": identity(output / "initramfs/manifest.json")}
        rootfs = output / "host-root"
        rootfs.mkdir()
        for name, mode, data, _, _ in tree:
            path = rootfs / name
            if stat.S_ISDIR(mode):
                path.mkdir(exist_ok=True)
                path.chmod(stat.S_IMODE(mode))
            elif stat.S_ISLNK(mode):
                path.symlink_to(data.decode("ascii"))
            elif stat.S_ISREG(mode):
                path.write_bytes(data)
                path.chmod(stat.S_IMODE(mode))
        # chroot changes only this bounded child; it mounts no host filesystem.
        run("native-host-smoke", [chroot, rootfs, "/usr/bin/p1-userspace"], output, 45)
        native = (output / "native-host-smoke.log").read_text()
        expected = ["P1:file-io PASS", "P1:mmap-mprotect PASS", "P1:fork-exec-wait PASS",
                    "P1:pthread-tls PASS", "P1:futex-wait-wake PASS", "P1:SUITE PASS"]
        require(all(x in native for x in expected) and " FAIL" not in native, "native-host probe incomplete")
        record["native_host_smoke"] = True
        record["result"] = "PASS"
    except Exception as error:
        record["result"] = "FAIL"
        record["error"] = repr(error)
    record["elapsed_seconds"] = round(time.monotonic() - start, 3)
    (output / "build-result.json").write_text(json.dumps(record, indent=2) + "\n")
    print(json.dumps(record, indent=2), flush=True)
    return 0 if record["result"] == "PASS" else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("output", "musl-archive", "busybox", "cc", "make", "host-deps"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--probe-source", type=Path, default=Path(__file__).with_name("userspace_probe.c"))
    parser.add_argument("--jobs", type=int, default=2)
    return build(parser.parse_args())


if __name__ == "__main__":
    raise SystemExit(main())
