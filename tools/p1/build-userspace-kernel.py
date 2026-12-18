#!/usr/bin/env python3
"""Build a separate P1 kernel from the preserved S27 source/toolchain.

Existing sources, toolchains and the accepted baseline are read-only inputs.
The recipe does not install a kernel, access a device or claim a guest boot.
Every output directory must be new; failed outputs are retained.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import subprocess
import time

BASELINE_SHA = "2950548ec391eadca3bfcc1cb25df50b94761264289ed6203427626b63b5bc81"
GCC_SHA = "a23ecab8ff08f09ad8c80602c2c5df7f49e09c25905cb8975902e101bf72635f"
MAKE_SHA = "8a229baf64671988cfb5af43ba3070c6ce7214cf32bcf96155115559d1466fa7"


def sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def config_values(text):
    values = {}
    for line in text.splitlines():
        if line.startswith("CONFIG_") and "=" in line:
            key, value = line.split("=", 1)
            values[key] = value
        elif re.fullmatch(r"# CONFIG_\w+ is not set", line):
            values[line.split()[1]] = "n"
    return values


def apply_fragment(baseline, fragment):
    changes = config_values(fragment)
    if not changes:
        raise ValueError("empty configuration fragment")
    result = []
    for line in baseline.splitlines():
        key = line.split("=", 1)[0] if line.startswith("CONFIG_") else None
        if re.fullmatch(r"# CONFIG_\w+ is not set", line):
            key = line.split()[1]
        if key not in changes:
            result.append(line)
    for key, value in changes.items():
        result.append(f"# {key} is not set" if value == "n" else f"{key}={value}")
    return "\n".join(result) + "\n", changes


def limits():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_AS, (4 * 1024**3, 4 * 1024**3))
    os.nice(10)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "baseline", "compiler", "kernel-tools", "host-deps",
                 "source-provenance", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--fragment", type=Path,
                        default=Path(__file__).with_name("linux-userspace.config"))
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    for name in ("source", "baseline", "compiler", "kernel_tools", "host_deps",
                 "source_provenance", "fragment"):
        setattr(args, name, getattr(args, name).resolve(strict=True))
    output = args.output.absolute()
    if output.exists() or output.is_symlink() or not output.parent.is_dir():
        raise ValueError("output must be a new directory under an existing parent")
    if output.is_relative_to(args.source):
        raise ValueError("out-of-tree build output required")
    make = args.kernel_tools / "usr/bin/make"
    gcc = args.host_deps / "usr/bin/x86_64-linux-gnu-gcc-14"
    if sha(args.baseline) != BASELINE_SHA:
        raise ValueError("accepted S27 baseline hash mismatch")
    if sha(gcc) != GCC_SHA or sha(make) != MAKE_SHA:
        raise ValueError("preserved GCC14/make identity mismatch")
    config, requested = apply_fragment(args.baseline.read_text(), args.fragment.read_text())
    output.mkdir()
    build = output / "build"
    build.mkdir()
    (build / ".config").write_text(config)
    env = os.environ.copy()
    for key in ("CFLAGS", "CPPFLAGS", "CXXFLAGS", "LDFLAGS", "MAKEFLAGS",
                "KCFLAGS", "KCONFIG_ALLCONFIG", "CROSS_COMPILE", "CC", "HOSTCC"):
        env.pop(key, None)
    env.update({
        "PATH": str(args.compiler.parent) + ":" + str(args.kernel_tools / "usr/bin") +
                ":" + str(args.host_deps / "usr/bin") + ":/usr/bin:/bin",
        "LD_LIBRARY_PATH": str(args.kernel_tools / "usr/lib/x86_64-linux-gnu") +
                           ":" + str(args.host_deps / "usr/lib/x86_64-linux-gnu"),
        "BISON_PKGDATADIR": str(args.kernel_tools / "usr/share/bison"),
        "M4": str(args.kernel_tools / "usr/bin/m4"),
        "LC_ALL": "C", "TZ": "UTC", "SOURCE_DATE_EPOCH": "0",
        "KBUILD_BUILD_TIMESTAMP": "Thu Jan 1 00:00:00 UTC 1970",
        "KBUILD_BUILD_USER": "exoboot", "KBUILD_BUILD_HOST": "p1",
        "KBUILD_BUILD_VERSION": "1", "KCONFIG_NOTIMESTAMP": "1",
        "PKG_CONFIG_SYSROOT_DIR": str(args.kernel_tools),
        "PKG_CONFIG_LIBDIR": str(args.kernel_tools / "usr/lib/x86_64-linux-gnu/pkgconfig"),
    })
    command = [str(make), "-C", str(args.source), "O=" + str(build), "ARCH=x86_64",
               "CC=" + str(args.compiler), "HOSTCC=" + str(args.compiler)]
    for key, tool in (("LD", "ld"), ("AR", "ar"), ("NM", "nm"),
                      ("OBJCOPY", "objcopy"), ("OBJDUMP", "objdump"), ("STRIP", "strip")):
        command.append(key + "=" + str(args.host_deps / "usr/bin" / tool))
    command += ["HOSTCFLAGS=-O2 -I" + str(args.kernel_tools / "usr/include"),
                "HOSTLDFLAGS=-L" + str(args.kernel_tools / "usr/lib/x86_64-linux-gnu"),
                "KCFLAGS=-ffile-prefix-map=" + str(args.source) + "=. -ffile-prefix-map=" +
                str(build) + "=build"]
    input_paths = {"baseline": args.baseline, "fragment": args.fragment,
                   "compiler_wrapper": args.compiler, "gcc": gcc, "make": make,
                   "source_provenance": args.source_provenance,
                   "source_makefile": args.source / "Makefile"}
    record = {
        "schema": "p1-linux-userspace-kernel-build-v1", "result": "RUNNING",
        "physical_execution": False, "guest_execution": False, "system_install": False,
        "source": str(args.source), "output": str(output), "jobs": args.jobs,
        "recipe_sha256": sha(Path(__file__)), "requested": requested,
        "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "inputs": {name: {"path": str(path), "bytes": path.stat().st_size,
                          "sha256": sha(path)} for name, path in input_paths.items()},
        "environment": {key: env[key] for key in ("PATH", "LD_LIBRARY_PATH", "LC_ALL", "TZ",
            "SOURCE_DATE_EPOCH", "KBUILD_BUILD_TIMESTAMP", "KBUILD_BUILD_USER",
            "KBUILD_BUILD_HOST", "KBUILD_BUILD_VERSION", "KCONFIG_NOTIMESTAMP")},
        "steps": [],
    }
    started = time.monotonic()

    def run(name, extra, timeout):
        log_path = output / (name + ".log")
        cmd = command + extra
        before = time.monotonic()
        with log_path.open("xb") as log:
            process = subprocess.run(cmd, env=env, stdin=subprocess.DEVNULL, stdout=log,
                                     stderr=subprocess.STDOUT, preexec_fn=limits, timeout=timeout)
        record["steps"].append({"name": name, "command": cmd, "exit_code": process.returncode,
            "elapsed_seconds": round(time.monotonic() - before, 3), "log_sha256": sha(log_path)})
        if process.returncode:
            raise RuntimeError(name + " failed; see retained log")

    try:
        run("olddefconfig", ["olddefconfig"], 120)
        resolved = config_values((build / ".config").read_text())
        missing = {key: {"requested": value, "resolved": resolved.get(key)}
                   for key, value in requested.items() if resolved.get(key) != value}
        record["unresolved"] = missing
        if missing:
            raise RuntimeError("configuration did not resolve: " + json.dumps(missing))
        # A usable console and deterministic legacy-timer bootstrap stay enabled.
        for key in ("X86_64", "BINFMT_ELF", "BINFMT_SCRIPT", "FUTEX", "TTY",
                    "SERIAL_8250_CONSOLE", "HZ_PERIODIC", "HZ_100"):
            if resolved.get("CONFIG_" + key) != "y":
                raise RuntimeError("lost baseline requirement: " + key)
        run("bzImage", ["-j" + str(args.jobs), "bzImage"], 1800)
        record["artifacts"] = {name: {"bytes": (build / name).stat().st_size,
                                      "sha256": sha(build / name)}
            for name in ("arch/x86/boot/bzImage", "vmlinux", "System.map", ".config",
                         "include/generated/compile.h")}
        record["inputs_unchanged"] = all(sha(path) == record["inputs"][name]["sha256"]
                                         for name, path in input_paths.items())
        if not record["inputs_unchanged"]:
            raise RuntimeError("an input identity changed during build")
        record["result"] = "BUILD_ONLY_PASS"
    except Exception as error:
        record["result"] = "FAIL"
        record["error"] = repr(error)
        raise
    finally:
        record["elapsed_seconds"] = round(time.monotonic() - started, 3)
        with (output / "build-result.json").open("x") as stream:
            json.dump(record, stream, indent=2)
            stream.write("\n")
        print(json.dumps(record, indent=2), flush=True)


if __name__ == "__main__":
    main()
