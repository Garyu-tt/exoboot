#!/usr/bin/env python3
"""Build a pinned ARM64 VirGL add-on for the already qualified private EGL runtime."""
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

COMMIT = "ca50e008863837e094747a69974dde3ae148aeaa"
SOURCE_URL = "https://gitlab.freedesktop.org/api/v4/projects/virgl%2Fvirglrenderer/repository/archive.tar.gz?sha=" + COMMIT
SOURCE_SHA256 = "a52334a12e2994c88f4a693e0ab6c334ffc054e11da308be2c5bd3a2c30eb21f"
BASE_MANIFEST_SHA256 = "291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d"
PACKAGES = [
    ("pool/main/libe/libepoxy/libepoxy-dev_1.5.10-1_arm64.deb", "d7fcaee79487417540281c764af88c3297dad50403904e835b6f8199ddbfe108"),
    ("pool/main/libe/libepoxy/libepoxy0_1.5.10-1_arm64.deb", "eb9c207a8fb36deda101ebcaec18218cd041549170a6f03904c50d17f4f726ba"),
    ("pool/main/libg/libglvnd/libopengl0_1.4.0-1_arm64.deb", "559907bc5c4d84eabff55b4965b39281fd3091fb4c45c4bb2901e4e8f1b0a012"),
]
MESON_OPTIONS = ["-Dplatforms=[]", "-Dvenus=false", "-Ddrm-renderers=[]", "-Dvideo=false",
                 "-Dtests=false", "-Dcheck-gl-errors=true", "-Dtracing=none"]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def emit(value):
    print(json.dumps(value), flush=True)


def download(url, path, digest):
    if not path.exists():
        temporary = path.with_suffix(path.suffix + ".partial")
        with urllib.request.urlopen(url, timeout=60) as response, temporary.open("wb") as out:
            shutil.copyfileobj(response, out)
        if sha(temporary.read_bytes()) != digest:
            raise ValueError(f"download hash mismatch: {url}")
        temporary.replace(path)
    if sha(path.read_bytes()) != digest:
        raise ValueError(f"cache hash mismatch: {path}")
    emit({"event": "download_verified", "path": str(path), "sha256": digest})


def elf_needed(data):
    if data[:6] != b"\x7fELF\x02\x01":
        raise ValueError("expected little-endian ELF64")
    header = struct.unpack_from("<16sHHIQQQIHHHHHH", data)
    if header[2] != 183:
        raise ValueError("expected AArch64 ELF")
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, header[6] + i * header[11]) for i in range(header[12])]
    needed = []
    for section in sections:
        if section[1] != 6:
            continue
        strings = sections[section[6]]
        table = data[strings[4]:strings[4] + strings[5]]
        for offset in range(section[4], section[4] + section[5], section[9]):
            tag, value = struct.unpack_from("<QQ", data, offset)
            if tag == 1:
                needed.append(table[value:].split(b"\0", 1)[0].decode())
    return needed


def run(command, work, name, env=None, timeout=300):
    emit({"event": "command_start", "name": name, "command": [str(x) for x in command]})
    with (work / (name + ".stdout")).open("wb") as stdout, (work / (name + ".stderr")).open("wb") as stderr:
        result = subprocess.run(command, stdout=stdout, stderr=stderr, env=env, timeout=timeout)
    emit({"event": "command_complete", "name": name, "returncode": result.returncode})
    if result.returncode:
        raise RuntimeError(f"{name} failed: see {work}/{name}.stdout and .stderr")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", required=True, type=Path)
    parser.add_argument("--egl-build", required=True, type=Path, help="verified build-v2 with runtime/ and include/")
    parser.add_argument("--package-cache", type=Path)
    parser.add_argument("--source", type=Path, default=Path(__file__).with_name("host-virgl-probe.c"))
    parser.add_argument("--cc", default="aarch64-linux-gnu-gcc")
    parser.add_argument("--ar", default="aarch64-linux-gnu-ar")
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()
    work = args.work_dir.resolve()
    if work.exists() and any(work.iterdir()):
        parser.error("--work-dir must be new or empty")
    work.mkdir(parents=True, exist_ok=True)
    base = args.egl_build.resolve()
    base_runtime = base / "runtime"
    base_manifest_bytes = (base_runtime / "MANIFEST.json").read_bytes()
    if sha(base_manifest_bytes) != BASE_MANIFEST_SHA256:
        raise ValueError("EGL base manifest differs from the physically qualified build-v2")
    base_manifest = json.loads(base_manifest_bytes)
    for entry in base_manifest["files"]:
        if sha((base_runtime / entry["path"]).read_bytes()) != entry["sha256"]:
            raise ValueError("EGL base file digest mismatch: " + entry["path"])
    cache = (args.package_cache or work / "packages").resolve()
    cache.mkdir(parents=True, exist_ok=True)
    source_archive = cache / ("virglrenderer-" + COMMIT + ".tar.gz")
    download(SOURCE_URL, source_archive, SOURCE_SHA256)
    source_parent = work / "source"
    source_parent.mkdir()
    with tarfile.open(source_archive) as archive:
        prefix = archive.getmembers()[0].name.split("/")[0]
        archive.extractall(source_parent, filter="data")
    source = source_parent / prefix
    extracted = work / "dependencies"
    extracted.mkdir()
    packages = []
    for relative, digest in PACKAGES:
        url = "https://ports.ubuntu.com/ubuntu-ports/" + relative
        package = cache / Path(relative).name
        download(url, package, digest)
        run(["dpkg-deb", "-x", str(package), str(extracted)], work, package.stem + "-extract")
        packages.append({"url": url, "sha256": digest, "bytes": package.stat().st_size})
    runtime = work / "runtime"
    (runtime / "lib").mkdir(parents=True)
    (runtime / "bin").mkdir()
    (runtime / "src").mkdir()
    (runtime / "licenses").mkdir()
    for name in ("libepoxy.so.0", "libOpenGL.so.0"):
        origin = extracted / "usr/lib/aarch64-linux-gnu" / name
        (runtime / "lib" / name).write_bytes(origin.read_bytes())
    for name in ("libepoxy0", "libepoxy-dev", "libopengl0"):
        (runtime / "licenses" / (name + "-copyright")).write_bytes((extracted / "usr/share/doc" / name / "copyright").read_bytes())
    (runtime / "licenses" / "virglrenderer-COPYING").write_bytes((source / "COPYING").read_bytes())
    shutil.copyfile(args.source, runtime / "src/host-virgl-probe.c")
    # Retain the unchanged MIT-licensed upstream encoder actually compiled here.
    for name in ("testvirgl_encode.c", "testvirgl_encode.h", "testvirgl.h"):
        shutil.copyfile(source / "tests" / name, runtime / "src" / name)
    pc = work / "pkgconfig"
    pc.mkdir()
    (pc / "epoxy.pc").write_text(
        "Name: epoxy\nDescription: pinned private libepoxy\nVersion: 1.5.10\n"
        f"Libs: -L{runtime / 'lib'} -l:libepoxy.so.0\n"
        f"Cflags: -I{extracted / 'usr/include'}\nepoxy_has_egl=1\nepoxy_has_glx=1\n")
    compiler = shutil.which(args.cc)
    archiver = shutil.which(args.ar)
    if not compiler or not archiver:
        raise ValueError("missing AArch64 toolchain")
    cross = work / "aarch64.ini"
    cross.write_text("[binaries]\n" + f"c = '{compiler}'\nar = '{archiver}'\npkg-config = 'pkg-config'\n"
        "[host_machine]\nsystem = 'linux'\ncpu_family = 'aarch64'\ncpu = 'armv8-a'\nendian = 'little'\n"
        "[properties]\nneeds_exe_wrapper = true\n")
    env = os.environ.copy()
    env.update({"PKG_CONFIG_LIBDIR": str(pc), "PKG_CONFIG_PATH": ""})
    build = work / "build"
    run(["meson", "setup", str(build), str(source), "--cross-file", str(cross)] + MESON_OPTIONS,
        work, "configure", env)
    run(["meson", "compile", "-C", str(build), "-j", str(args.jobs)], work, "compile-virgl", env)
    library = build / "src/libvirglrenderer.so.1.11.0"
    shutil.copyfile(library, runtime / "lib/libvirglrenderer.so.1")
    include = [source / "src", build, build / "src", source / "tests", source / "src/gallium/include",
               source / "src/gallium/auxiliary", source / "src/mesa", source / "src/mesa/compat",
               source / "src/mesa/pipe", source / "src/mesa/util", build / "src/gallium",
               extracted / "usr/include", base / "include"]
    binary = runtime / "bin/host-virgl-probe"
    command = [compiler, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-DHAVE_CONFIG_H=1",
               "-include", str(build / "config.h")] + ["-I" + str(path) for path in include] + [
               str(runtime / "src/host-virgl-probe.c"), str(source / "tests/testvirgl_encode.c"),
               "-L" + str(runtime / "lib"), "-l:libvirglrenderer.so.1",
               str(build / "src/gallium/libgallium.a"), str(build / "src/mesa/libmesa.a"),
               "-l:libepoxy.so.0", "-lm", "-ldl", "-pthread",
               "-Wl,-rpath-link," + str(base_runtime / "lib"), "-o", str(binary)]
    run(command, work, "compile-probe", env)
    launcher = runtime / "run-host-virgl-probe.sh"
    launcher.write_text('''#!/bin/sh
set -eu
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "$#" -lt 1 ]; then
    echo "usage: $0 /absolute/path/to/qualified-egl-runtime [probe arguments]" >&2
    exit 2
fi
egl_dir=$1
shift
case "$egl_dir" in /*) ;; *) echo "EGL runtime path must be absolute" >&2; exit 2 ;; esac
test -r "$egl_dir/MANIFEST.json"
test -x "$egl_dir/lib/ld-linux-aarch64.so.1"
unset LD_PRELOAD LD_AUDIT
export __EGL_VENDOR_LIBRARY_FILENAMES="$egl_dir/nvidia.json"
exec "$egl_dir/lib/ld-linux-aarch64.so.1" --inhibit-cache --library-path "$probe_dir/lib:$egl_dir/lib" "$probe_dir/bin/host-virgl-probe" "$@"
''')
    launcher.chmod(0o755)
    files = []
    available = {p.name for p in (runtime / "lib").iterdir()} | {p.name for p in (base_runtime / "lib").iterdir()}
    for path in sorted(runtime.rglob("*")):
        if not path.is_file():
            continue
        data = path.read_bytes()
        entry = {"path": path.relative_to(runtime).as_posix(), "bytes": len(data), "sha256": sha(data)}
        if data.startswith(b"\x7fELF"):
            entry["needed"] = elf_needed(data)
            missing = set(entry["needed"]) - available
            if missing:
                raise ValueError(f"unresolved dependencies {entry['path']}: {missing}")
        files.append(entry)
    manifest = {"schema": "p1-host-virgl-probe-v1", "virglrenderer": {"version": "1.3.0", "commit": COMMIT,
        "url": SOURCE_URL, "archive_sha256": SOURCE_SHA256, "meson_options": MESON_OPTIONS,
        "upstream_source_modified": False}, "packages": packages, "files": files,
        "base_egl_manifest_sha256": BASE_MANIFEST_SHA256,
        "base_egl_required_files": base_manifest["files"],
        "compiler": {"path": compiler, "sha256": sha(Path(compiler).read_bytes()),
                     "version": subprocess.check_output([compiler, "--version"], text=True).splitlines()[0],
                     "command": command},
        "scope": "Native host VirGL protocol shader/clear/draw/fence/readback; no guest GPU or presentation",
        "physical_test_performed": False}
    (runtime / "MANIFEST.json").write_text(json.dumps(manifest, indent=2) + "\n")
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for path in sorted(runtime.rglob("*")):
            if not path.is_file():
                continue
            data = path.read_bytes()
            member = tarfile.TarInfo(path.relative_to(runtime).as_posix())
            member.size = len(data); member.mode = 0o755 if os.access(path, os.X_OK) else 0o644
            member.uid = member.gid = member.mtime = 0
            archive.addfile(member, io.BytesIO(data))
    archive_path = work / "host-virgl-probe-arm64-addon.tar.gz"
    archive_path.write_bytes(gzip.compress(raw.getvalue(), compresslevel=9, mtime=0))
    receipt = {"path": str(archive_path), "bytes": archive_path.stat().st_size,
               "sha256": sha(archive_path.read_bytes()), "manifest_sha256": sha((runtime / "MANIFEST.json").read_bytes()),
               "source_sha256": sha(args.source.read_bytes()), "binary_sha256": sha(binary.read_bytes()),
               "physical_test_performed": False}
    (work / "bundle-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    emit({"event": "bundle_ready", **receipt})


if __name__ == "__main__":
    main()
