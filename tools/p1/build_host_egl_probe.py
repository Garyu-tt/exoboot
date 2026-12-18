#!/usr/bin/env python3
"""Build an isolated native ARM64 EGL probe; never install packages or load drivers."""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tarfile
import urllib.request

NVIDIA_REF = "7fa2fcc4b560a814bf70279f24a637e52425c158"
NVIDIA_BASE = f"https://raw.githubusercontent.com/theofficialgman/l4t-debs/{NVIDIA_REF}/pool/main/n"
UBUNTU_BASE = "https://ports.ubuntu.com/ubuntu-ports/pool/main/libg/libglvnd"
PACKAGES = [
    ("nvidia-l4t-core", "32.3.1-20191209225816", "7ce24920c1bf37eea5752967480e68bef637efafd425691ab69ef5b91e208855"),
    ("nvidia-l4t-3d-core", "32.3.1-20191209225816", "9c49573477bde578e9f06a52f3fa230f2a7a2ad42b592abf9e43e9d04387641f"),
    ("libegl1", "1.4.0-1", "13227c1e594d4e6457831f3ef4eb2dff2614dc65e4622f69f2de0105d0acce54"),
    ("libgles2", "1.4.0-1", "9bf9ad9dbaa08ffb84bd3af8f128b218590820d939f49bd5ab8de7e242c99677"),
    ("libglvnd0", "1.4.0-1", "47e4a53b0b3bbf007e2e4e7efb481ec4db4d127914b0d355550092549911a99d"),
    ("libegl-dev", "1.4.0-1", "1f53fa94e44de1e386c11a7b84f441b4e67afe632264af0437fcc3a5d43efb4e"),
    ("libgles-dev", "1.4.0-1", "eff08d1b443dd36d30b908d0122c8085319445d190040db1ff50eb244a28fb3a"),
    ("libgl-dev", "1.4.0-1", "f1a0c13d86e54d43bfe228a5335925dbd88420f5a2e5b1ec93b53059cf31c848"),
]
LIBRARY_NAMES = {
    "libEGL.so.1.1.0": "libEGL.so.1",
    "libGLESv2.so.2.1.0": "libGLESv2.so.2",
    "libGLdispatch.so.0.0.0": "libGLdispatch.so.0",
}
NVIDIA_LIBRARIES = {
    "libEGL_nvidia.so.0", "libGLESv2_nvidia.so.2",
    "libnvidia-eglcore.so.32.3.1", "libnvidia-glsi.so.32.3.1",
    "libnvidia-rmapi-tegra.so.32.3.1", "libnvidia-glvkspirv.so.32.3.1",
    "libnvidia-tls.so.32.3.1", "libnvwinsys.so", "libdrm.so.2", "libnvll.so",
    "libnvrm.so", "libnvrm_gpu.so", "libnvrm_graphics.so", "libnvos.so",
    "libnvdc.so", "libnvimp.so",
}
RUNTIME_LIBRARIES = (
    "ld-linux-aarch64.so.1", "libc.so.6", "libdl.so.2", "libm.so.6",
    "libpthread.so.0", "librt.so.1", "libgcc_s.so.1", "libstdc++.so.6",
)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def emit(value):
    print(json.dumps(value), flush=True)


def elf_needed(data):
    if data[:6] != b"\x7fELF\x02\x01":
        raise ValueError("expected little-endian ELF64")
    hdr = struct.unpack_from("<16sHHIQQQIHHHHHH", data)
    if hdr[2] != 183:
        raise ValueError(f"expected AArch64, got ELF machine {hdr[2]}")
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, hdr[6] + i * hdr[11]) for i in range(hdr[12])]
    needed = []
    for section in sections:
        if section[1] != 6:  # SHT_DYNAMIC
            continue
        strings = sections[section[6]]
        table = data[strings[4]:strings[4] + strings[5]]
        for offset in range(section[4], section[4] + section[5], section[9]):
            tag, value = struct.unpack_from("<QQ", data, offset)
            if tag == 1:  # DT_NEEDED
                needed.append(table[value:].split(b"\0", 1)[0].decode())
    return needed


def archive_tree(directory, destination):
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for path in sorted(directory.rglob("*")):
            if not path.is_file() or path.is_symlink():
                continue
            data = path.read_bytes()
            member = tarfile.TarInfo(path.relative_to(directory).as_posix())
            member.size = len(data)
            member.mode = 0o755 if os.access(path, os.X_OK) else 0o644
            member.uid = member.gid = member.mtime = 0
            archive.addfile(member, io.BytesIO(data))
    destination.write_bytes(gzip.compress(raw.getvalue(), compresslevel=9, mtime=0))
    return {"path": str(destination), "bytes": destination.stat().st_size,
            "sha256": sha(destination.read_bytes()), "uncompressed_tar_bytes": len(raw.getvalue())}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", required=True, type=Path, help="new dedicated output directory")
    parser.add_argument("--package-cache", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).with_name("host-egl-probe.c"))
    parser.add_argument("--cc", default="aarch64-linux-gnu-gcc")
    parser.add_argument("--sysroot-libs", type=Path, default=Path("/usr/aarch64-linux-gnu/lib"))
    parser.add_argument("--prepare-only", action="store_true", help="extract libraries and headers without a compiler")
    args = parser.parse_args()
    work = args.work_dir.resolve()
    if work.exists() and any(work.iterdir()):
        parser.error("--work-dir must be new or empty; preserve previous build receipts")
    work.mkdir(parents=True, exist_ok=True)
    cache = (args.package_cache or work / "packages").resolve()
    cache.mkdir(parents=True, exist_ok=True)
    runtime = work / "runtime"
    (runtime / "lib").mkdir(parents=True)
    (runtime / "bin").mkdir()
    include = work / "include"
    sources, files = [], []

    def write(path, data, source, executable=False):
        path.parent.mkdir(parents=True, exist_ok=True)
        if path.exists() and path.read_bytes() != data:
            raise ValueError(f"conflicting extracted file: {path}")
        path.write_bytes(data)
        path.chmod(0o755 if executable else 0o644)
        if path.is_relative_to(runtime):
            entry = {"path": path.relative_to(runtime).as_posix(), "bytes": len(data),
                     "sha256": sha(data), "source": source}
            if data.startswith(b"\x7fELF"):
                entry["needed"] = elf_needed(data)
            files.append(entry)

    for name, version, digest in PACKAGES:
        filename = f"{name}_{version}_arm64.deb"
        url = f"{NVIDIA_BASE}/{name}/{filename}" if name.startswith("nvidia-") else f"{UBUNTU_BASE}/{filename}"
        package = cache / filename
        if not package.exists():
            temporary = package.with_suffix(".deb.partial")
            with urllib.request.urlopen(url, timeout=60) as response, temporary.open("wb") as output:
                shutil.copyfileobj(response, output)
            if sha(temporary.read_bytes()) != digest:
                raise ValueError(f"package SHA-256 mismatch: {filename}")
            temporary.replace(package)
        if sha(package.read_bytes()) != digest:
            raise ValueError(f"cached package SHA-256 mismatch: {filename}")
        sources.append({"name": filename, "url": url, "bytes": package.stat().st_size, "sha256": digest})
        emit({"event": "package_verified", "name": filename, "sha256": digest})
        process = subprocess.Popen(["dpkg-deb", "--fsys-tarfile", str(package)], stdout=subprocess.PIPE)
        with tarfile.open(fileobj=process.stdout, mode="r|") as archive:
            for member in archive:
                if not member.isfile():
                    continue
                path = Path(member.name.removeprefix("./"))
                if path.is_absolute() or ".." in path.parts:
                    raise ValueError("unsafe package member")
                basename = path.name
                if basename in NVIDIA_LIBRARIES or basename in LIBRARY_NAMES:
                    write(runtime / "lib" / LIBRARY_NAMES.get(basename, basename), archive.extractfile(member).read(),
                          f"{filename}:{member.name}")
                elif path.parts[:3] == ("usr", "include", "EGL") or path.parts[:3] == ("usr", "include", "KHR") or (
                    path.parts[:3] == ("usr", "include", "GLES2") and basename in ("gl2.h", "gl2platform.h")
                ):
                    write(include / Path(*path.parts[2:]), archive.extractfile(member).read(), f"{filename}:{member.name}")
                elif path.parts[:3] == ("usr", "share", "doc") and "changelog" not in basename:
                    write(runtime / "licenses" / name / basename, archive.extractfile(member).read(),
                          f"{filename}:{member.name}")
        process.stdout.close()
        if process.wait():
            raise RuntimeError(f"dpkg-deb extraction failed: {filename}")

    expected = NVIDIA_LIBRARIES | set(LIBRARY_NAMES.values())
    missing = expected - {p.name for p in (runtime / "lib").iterdir()}
    if missing:
        raise ValueError(f"missing driver/dispatch libraries: {sorted(missing)}")
    write(runtime / "nvidia.json", b'{"file_format_version":"1.0.0","ICD":{"library_path":"libEGL_nvidia.so.0"}}\n', "generated")
    launcher = b'''#!/bin/sh
set -eu
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
unset LD_PRELOAD LD_AUDIT
export __EGL_VENDOR_LIBRARY_FILENAMES="$probe_dir/nvidia.json"
exec "$probe_dir/lib/ld-linux-aarch64.so.1" --inhibit-cache --library-path "$probe_dir/lib" "$probe_dir/bin/host-egl-probe" "$@"
'''
    write(runtime / "run-host-egl-probe.sh", launcher, "generated", executable=True)
    source_bytes = args.source.read_bytes()
    write(runtime / "src" / "host-egl-probe.c", source_bytes, str(args.source.resolve()))
    toolchain = None
    if not args.prepare_only:
        for name in RUNTIME_LIBRARIES:
            original = args.sysroot_libs / name
            write(runtime / "lib" / name, original.read_bytes(), str(original.resolve()), executable=name.startswith("ld-linux"))
        compiler = shutil.which(args.cc)
        if compiler is None:
            raise ValueError(f"compiler not found: {args.cc}")
        binary = runtime / "bin" / "host-egl-probe"
        command = [compiler, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-I", str(include),
                   f"-ffile-prefix-map={args.source.resolve().parent}=.", str(args.source.resolve()), "-ldl", "-o", str(binary)]
        compilation = subprocess.run(command, capture_output=True, text=True, timeout=120)
        (work / "compile.stdout").write_text(compilation.stdout)
        (work / "compile.stderr").write_text(compilation.stderr)
        if compilation.returncode:
            raise RuntimeError(f"compiler failed: {compilation.stderr}")
        write(binary, binary.read_bytes(), "compiled source", executable=True)
        toolchain = {"compiler": compiler, "compiler_sha256": sha(Path(compiler).read_bytes()),
                     "compiler_version": subprocess.check_output([compiler, "--version"], text=True).splitlines()[0],
                     "command": command, "source_sha256": sha(source_bytes), "compile_returncode": compilation.returncode}
        available = {path.name for path in (runtime / "lib").iterdir()}
        unresolved = [{"path": entry["path"], "needed": dep} for entry in files for dep in entry.get("needed", []) if dep not in available]
        if unresolved:
            raise ValueError(f"unresolved ELF dependencies: {unresolved}")
        emit({"event": "elf_dependency_closure", "unresolved": []})
    manifest = {"schema": "p1-native-egl-probe-v1", "packages": sources, "toolchain": toolchain,
                "files": files, "prepare_only": args.prepare_only, "physical_test_performed": False,
                "scope": "Native host offscreen EGLDevice/GLES2 only; no module loading, window system, modeset or guest GPU."}
    (runtime / "MANIFEST.json").write_text(json.dumps(manifest, indent=2) + "\n")
    if args.prepare_only:
        emit({"event": "prepared", "runtime": str(runtime), "include": str(include)})
    else:
        receipt = archive_tree(runtime, work / "host-egl-probe-arm64.tar.gz")
        (work / "bundle-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
        emit({"event": "bundle_ready", **receipt})


if __name__ == "__main__":
    main()
