#!/usr/bin/env python3
"""Rebuild the pinned P0 musl shell from existing inputs in a NEW directory.

No downloads, package installation, physical-device access or source reuse.
Only the selected output directory is written. The unchanged image builder
packages the same INIT. Hosted smoke checks do not claim guest acceptance.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import shlex
import shutil
import subprocess
import sys
import tarfile
import time

EPOCH = "1735689600"
FLAGS = "-O2 -fno-tree-vectorize -fno-tree-slp-vectorize"
MUSL_SHA = "a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4"
BUSYBOX_SOURCE_SHA = "3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4"
HOST_BUSYBOX_SHA = "7ae95c260622412ceba6eb9f45d68f616cdc091a1d71d6c0a08b5875bb2c31dd"
BUILDER_SHA = "4efcce8f7537cbcc6ba0a375ca78a491787f18dd7f4f374395f82509af28801b"
GCC_SHA = "a23ecab8ff08f09ad8c80602c2c5df7f49e09c25905cb8975902e101bf72635f"
MAKE_SHA = "8a229baf64671988cfb5af43ba3070c6ce7214cf32bcf96155115559d1466fa7"
CONFIG_SHA = "38b0180ddb8e2fde8df202f3403fde19630ddeb7f62412c9f8277c7aa1d41a31"
EXPECTED_BINARY_SHA = "993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333"
EXPECTED_IMAGE_SHA = "76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08"
SELECTED = (
    "STATIC", "LFS", "SHOW_USAGE", "ASH", "SH_IS_ASH", "ASH_JOB_CONTROL",
    "ASH_ALIAS", "ASH_OPTIMIZE_FOR_SIZE", "ASH_INTERNAL_GLOB", "ASH_ECHO",
    "ASH_PRINTF", "ASH_TEST", "ASH_GETOPTS", "ASH_CMDCMD", "FEATURE_SH_MATH",
    "FEATURE_SH_MATH_64", "FEATURE_SH_EXTRA_QUIET", "ECHO", "PRINTF", "TEST",
    "CAT", "LS", "PWD", "MKDIR", "MOUNT", "FEATURE_MOUNT_FLAGS", "SETSID",
    "CTTYHACK", "UNAME", "SLEEP", "TRUE", "FALSE",
)
APPLETS = {
    "ash", "cat", "cttyhack", "echo", "false", "ls", "mkdir", "mount",
    "printf", "pwd", "setsid", "sh", "sleep", "test", "true", "uname",
}


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_json(path, value):
    with path.open("x") as stream:
        json.dump(value, stream, indent=2)
        stream.write("\n")


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def child_limits():
    resource.setrlimit(resource.RLIMIT_AS, (3 * 1024**3, 3 * 1024**3))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    os.nice(10)


def build(args):
    started = time.monotonic()
    # Resolve supplied inputs before creating the output; all are read-only.
    for key in ("musl_archive", "busybox_archive", "cc", "make", "host_deps",
                "host_busybox", "image_builder"):
        setattr(args, key, getattr(args, key).resolve(strict=True))
    output = args.output.absolute()
    require(not output.exists() and not output.is_symlink(), "output must not exist")
    require(output.parent.is_dir(), "output parent must exist")
    require(1 <= args.jobs <= 2, "jobs must be 1 or 2")
    require(sha(args.musl_archive) == MUSL_SHA, "musl source hash mismatch")
    require(sha(args.busybox_archive) == BUSYBOX_SOURCE_SHA, "BusyBox source hash mismatch")
    require(sha(args.host_busybox) == HOST_BUSYBOX_SHA, "host bzip2 helper hash mismatch")
    require(sha(args.image_builder) == BUILDER_SHA, "unchanged INIT builder hash mismatch")
    gcc = args.host_deps / "usr/bin/x86_64-linux-gnu-gcc-14"
    require(sha(gcc) == GCC_SHA and sha(args.make) == MAKE_SHA, "pinned toolchain hash mismatch")
    output.mkdir()  # Exclusive creation; failed builds remain available for diagnosis.
    record = {
        "format_version": 1,
        "purpose": "Independent clean reproduction of the P0 musl shell input",
        "physical_execution": False, "guest_execution": False,
        "system_install": False, "network_downloads": False,
        "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "recipe_sha256": sha(Path(__file__)),
        "output": str(output), "steps": [], "result": "RUNNING",
        "expected_binary_sha256": EXPECTED_BINARY_SHA,
        "expected_image_sha256": EXPECTED_IMAGE_SHA,
        "inputs": {},
    }
    for key in ("musl_archive", "busybox_archive", "cc", "make", "host_busybox", "image_builder"):
        path = getattr(args, key)
        record["inputs"][key] = {"path": str(path), "bytes": path.stat().st_size, "sha256": sha(path)}
    record["inputs"]["gcc"] = {"path": str(gcc), "sha256": sha(gcc)}
    env = os.environ.copy()
    env.update(PATH=str(output / "bin") + ":" + str(args.make.parent) + ":" +
               str(args.host_deps / "usr/bin") + ":/usr/bin:/bin",
               LD_LIBRARY_PATH=str(args.host_deps / "usr/lib/x86_64-linux-gnu"),
               SOURCE_DATE_EPOCH=EPOCH, KCONFIG_NOTIMESTAMP="1", LC_ALL="C")
    # Do not let ambient compiler/make options alter this pinned build.
    for key in ("CFLAGS", "CPPFLAGS", "LDFLAGS", "CXXFLAGS", "MAKEFLAGS",
                "KCONFIG_ALLCONFIG", "CROSS_COMPILE", "CC", "HOSTCC"):
        env.pop(key, None)
    record["environment"] = {key: env[key] for key in
        ("PATH", "LD_LIBRARY_PATH", "SOURCE_DATE_EPOCH", "KCONFIG_NOTIMESTAMP", "LC_ALL")}

    def run(name, command, cwd, timeout=180, input_bytes=None):
        command = [str(x) for x in command]
        t0 = time.monotonic()
        log_path = output / (name + ".log")
        with log_path.open("xb") as log:
            process = subprocess.run(command, cwd=cwd, env=env,
                input=input_bytes, stdin=subprocess.DEVNULL if input_bytes is None else None,
                stdout=log, stderr=subprocess.STDOUT, timeout=timeout,
                preexec_fn=child_limits)
        record["steps"].append({"name": name, "command": command, "cwd": str(cwd),
            "exit_code": process.returncode, "elapsed_seconds": round(time.monotonic() - t0, 3),
            "log_sha256": sha(log_path)})
        require(process.returncode == 0, name + " failed: " + str(process.returncode))

    try:
        sources = output / "sources"
        sources.mkdir()
        for path, name, top in ((args.musl_archive, "musl-1.2.5.tar.gz", "musl-1.2.5"),
                               (args.busybox_archive, "busybox-1.37.0.tar.bz2", "busybox-1.37.0")):
            archive = sources / name
            with archive.open("xb") as stream:
                stream.write(path.read_bytes())
            with tarfile.open(archive) as source:
                require(all(Path(m.name).parts and Path(m.name).parts[0] == top
                            for m in source), "unexpected source archive layout")
                source.extractall(sources, filter="data")
        prefix = output / "musl-prefix"
        musl = sources / "musl-1.2.5"
        run("musl-configure", ["./configure", "--prefix=" + str(prefix),
            "--syslibdir=" + str(prefix / "lib"), "--disable-shared", "--enable-wrapper=gcc",
            "CC=" + str(args.cc), "CFLAGS=" + FLAGS], musl, 60)
        run("musl-build", [args.make, "-j" + str(args.jobs)], musl)
        run("musl-stage", [args.make, "install"], musl, 60)
        record["musl_libc_sha256"] = sha(prefix / "lib/libc.a")

        bindir = output / "bin"
        bindir.mkdir()
        uapi = output / "kernel-uapi"
        uapi.mkdir()
        manifest = {}
        for name, relative in (("linux", "linux"), ("asm-generic", "asm-generic"),
                               ("asm", "x86_64-linux-gnu/asm"), ("mtd", "mtd")):
            target = args.host_deps / "usr/include" / relative
            require(target.is_dir(), "missing UAPI directory: " + str(target))
            (uapi / name).symlink_to(target, target_is_directory=True)
            for path in sorted(target.rglob("*")):
                if path.is_file():
                    manifest[name + "/" + str(path.relative_to(target))] = sha(path)
        write_json(output / "kernel-uapi-manifest.json", manifest)
        record["kernel_uapi_manifest_sha256"] = sha(output / "kernel-uapi-manifest.json")
        helpers = {
            "bzip2": "#!/bin/sh\nexec " + shlex.quote(str(args.host_busybox)) + " bzip2 \"$@\"\n",
            "musl-cc-uapi": "#!/bin/sh\nexec " + shlex.quote(str(prefix / "bin/musl-gcc")) +
                " -idirafter " + shlex.quote(str(uapi)) + " \"$@\"\n",
        }
        for name, content in helpers.items():
            with (bindir / name).open("x") as stream:
                stream.write(content)
            (bindir / name).chmod(0o755)
        record["helper_scripts_sha256"] = {name: sha(bindir / name) for name in helpers}

        busybox = sources / "busybox-1.37.0"
        common = [args.make, "CC=" + str(bindir / "musl-cc-uapi"),
                  "HOSTCC=" + str(args.cc), "ARCH=x86_64"]
        run("busybox-allnoconfig", common + ["allnoconfig"], busybox, 60)
        # This BusyBox Kconfig does not apply KCONFIG_ALLCONFIG. Start from
        # its all-disabled defaults, replace explicit entries, then oldconfig.
        changes = {"CONFIG_" + name: "y" for name in SELECTED}
        changes.update(CONFIG_EXTRA_CFLAGS='"' + FLAGS + '"', CONFIG_EXTRA_LDFLAGS='"-static"')
        config = busybox / ".config"
        lines = []
        for line in config.read_text().splitlines():
            key = line[2:].split()[0] if line.startswith("# CONFIG_") else line.split("=", 1)[0]
            if key not in changes:
                lines.append(line)
        lines += [key + "=" + value for key, value in changes.items()]
        config.write_text("\n".join(lines) + "\n")
        with (output / "busybox-miniconfig").open("x") as stream:
            stream.write("\n".join(key + "=" + value for key, value in changes.items()) + "\n")
        run("busybox-oldconfig", common + ["oldconfig"], busybox, 60, b"\n" * 4096)
        final_config = config.read_text()
        for name in SELECTED:
            require("CONFIG_" + name + "=y\n" in final_config, "missing option: " + name)
        require("# CONFIG_BUSYBOX is not set\n" in final_config, "unexpected BusyBox help/list applet")
        shutil.copyfile(config, output / "busybox.config")
        record["config_sha256"] = sha(output / "busybox.config")
        require(record["config_sha256"] == CONFIG_SHA, "final minimal configuration differs")
        run("busybox-build", common + ["-j" + str(args.jobs)], busybox)
        binary = output / "busybox-x86_64-musl"
        with binary.open("xb") as stream:
            stream.write((busybox / "busybox").read_bytes())
        binary.chmod(0o755)
        record["binary"] = {"path": str(binary), "bytes": binary.stat().st_size, "sha256": sha(binary)}
        run("busybox-readelf", [args.host_deps / "usr/bin/readelf", "-h", "-l", binary], output, 20)
        readelf = (output / "busybox-readelf.log").read_text()
        require("Advanced Micro Devices X86-64" in readelf and "INTERP" not in readelf,
                "BusyBox is not static x86-64")
        # CONFIG_BUSYBOX=n omits --list; validate the real generated table.
        table = busybox / "include/applet_tables.h"
        names = set(re.findall(r'"([A-Za-z0-9_]+)" "\\0"', table.read_text()))
        require(names == APPLETS, "unexpected generated applet set: " + repr(sorted(names)))
        record["applets"] = {"names": sorted(names), "table_sha256": sha(table),
                             "busybox_list_applet_disabled": True}
        run("busybox-host-smoke", [binary, "sh", "-c",
            'printf "HOSTED-ONLY musl smoke %s\\n" "$((17 * 19 + 23))"; '
            'test "$((17 * 19 + 23))" = 346'], output, 20)
        require((output / "busybox-host-smoke.log").read_text() == "HOSTED-ONLY musl smoke 346\n",
                "unexpected hosted smoke output")
        run("image-build", [sys.executable, args.image_builder, "--busybox", binary,
                            output / "initramfs"], output, 20)
        image = output / "initramfs/initramfs-shell.cpio.gz"
        record["image"] = {"path": str(image), "bytes": image.stat().st_size, "sha256": sha(image)}
        record["image_manifest_sha256"] = sha(output / "initramfs/manifest.json")
        record["binary_identical"] = record["binary"]["sha256"] == EXPECTED_BINARY_SHA
        record["image_identical"] = record["image"]["sha256"] == EXPECTED_IMAGE_SHA
        require(record["binary_identical"] and record["image_identical"], "output hash mismatch")
        record["result"] = "PASS"
    except Exception as error:
        record["result"] = "FAIL"
        record["error"] = repr(error)
    record["elapsed_seconds"] = round(time.monotonic() - started, 3)
    write_json(output / "build-result.json", record)
    print(json.dumps(record, indent=2), flush=True)
    return 0 if record["result"] == "PASS" else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("output", "musl-archive", "busybox-archive", "cc", "make",
                 "host-deps", "host-busybox", "image-builder"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()
    try:
        return build(args)
    except (OSError, RuntimeError) as error:
        parser.exit(1, str(error) + "\n")


if __name__ == "__main__":
    raise SystemExit(main())
