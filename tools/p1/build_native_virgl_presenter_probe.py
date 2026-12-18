#!/usr/bin/env python3
"""Private ARM64 build of the actual native presenter qualification probe.

Reuses the verified NVIDIA 32.3.1 EGL/VirGL/NvGlDemo closure. Does not install
packages or execute a GPU/display operation. QEMU gates only ELF loading/CLI.
"""
from pathlib import Path, PurePosixPath
import argparse
import gzip
import hashlib
import io
import json
import os
import shutil
import subprocess
import tarfile

EGL_MANIFEST = "291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d"
VIRGL_MANIFEST = "b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87"
NVGL_MANIFEST = "4a36afbdaf83a83a0b36783b3e626707eaf26a63aa6e5770f8824a5be01e9057"
NVGL_ARCHIVE = "81c82e4d4ccdbeb6fbe83cf0a4450dfcca7517e09205746a6c3004abc5b13746"
DRM_ARCHIVE = "81be549120f3b470e7a46a91065387c746f9f726c3647e8fdf6eb82fd36a3fff"
GLES_PACKAGE = "eff08d1b443dd36d30b908d0122c8085319445d190040db1ff50eb244a28fb3a"
COMPILER = "50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def json_file(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n")


def safe_unpack(path, digest, destination):
    data = path.read_bytes()
    if sha(data) != digest:
        raise ValueError("source archive mismatch: " + str(path))
    destination.mkdir()
    names = set()
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as archive:
        for entry in archive:
            name = PurePosixPath(entry.name)
            if (not entry.isfile() or name.is_absolute() or ".." in name.parts
                    or not name.parts or entry.name in names):
                raise ValueError("unsafe/duplicate source entry")
            names.add(entry.name)
            output = destination / Path(*name.parts)
            output.parent.mkdir(parents=True, exist_ok=True)
            with output.open("xb") as stream:
                stream.write(archive.extractfile(entry).read())
    return data


def qualified(runtime, digest):
    manifest = runtime / "MANIFEST.json"
    if sha(manifest.read_bytes()) != digest:
        raise ValueError("qualified manifest mismatch: " + str(manifest))
    for item in json.loads(manifest.read_text())["files"]:
        file = runtime / item["path"]
        if sha(file.read_bytes()) != item["sha256"]:
            raise ValueError("qualified dependency changed: " + str(file))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", type=Path, required=True)
    parser.add_argument("--sources", type=Path, required=True)
    parser.add_argument("--sources-sha256", required=True)
    parser.add_argument("--native-build", type=Path, required=True)
    parser.add_argument("--egl-build", type=Path, required=True)
    parser.add_argument("--virgl-build", type=Path, required=True)
    parser.add_argument("--gles-package", type=Path, required=True)
    args = parser.parse_args()
    work = args.work_dir.resolve()
    work.mkdir(exist_ok=False)
    egl = args.egl_build.resolve()
    virgl = args.virgl_build.resolve()
    native = args.native_build.resolve()
    for runtime, digest in [(egl / "runtime", EGL_MANIFEST),
                            (virgl / "runtime", VIRGL_MANIFEST),
                            (native / "runtime", NVGL_MANIFEST)]:
        qualified(runtime, digest)
    source = work / "source"
    source_bytes = safe_unpack(args.sources, args.sources_sha256, source)
    provenance = json.loads((source / "source-manifest.json").read_text())
    for item in provenance["files"]:
        path = source / item["path"]
        if sha(path.read_bytes()) != item["sha256"]:
            raise ValueError("source file mismatch: " + str(path))
    source_files = {p.relative_to(source).as_posix() for p in source.rglob("*") if p.is_file()}
    if source_files != {i["path"] for i in provenance["files"]} | {"source-manifest.json"}:
        raise ValueError("unexpected source archive files")
    exo = source / "exoboot/tools/p1"
    skr = source / "skrillex"
    nv = work / "nvgldemo"
    nv_bytes = safe_unpack(native / "runtime/nvgldemo-mit-sources-v1.tgz", NVGL_ARCHIVE, nv)
    drm = work / "drm-headers"
    drm_bytes = safe_unpack(native / "runtime/libdrm-headers-only-v1.tgz", DRM_ARCHIVE, drm)
    if sha(args.gles_package.read_bytes()) != GLES_PACKAGE:
        raise ValueError("original GLES header package mismatch")
    gles = work / "gles-headers"
    gles.mkdir()
    proc = subprocess.Popen(["dpkg-deb", "--fsys-tarfile", str(args.gles_package)], stdout=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdout, mode="r|") as archive:
        for entry in archive:
            name = entry.name.removeprefix("./")
            if entry.isfile() and name.startswith(("usr/include/GLES2/", "usr/include/GLES3/")) and name.endswith(".h"):
                path = gles / Path(name).relative_to("usr/include")
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(archive.extractfile(entry).read())
    if proc.wait() or not (gles / "GLES2/gl2ext.h").is_file():
        raise ValueError("GLES header extraction failed")
    upstream = list((virgl / "source").glob("virglrenderer-*"))
    if len(upstream) != 1:
        raise ValueError("ambiguous upstream renderer source")
    upstream = upstream[0]
    cc = shutil.which("aarch64-linux-gnu-gcc")
    if not cc or sha(Path(cc).read_bytes()) != COMPILER:
        raise ValueError("qualified ARM64 compiler mismatch")
    obj = work / "objects"
    obj.mkdir()
    commands = []

    def run(name, argv, status=0):
        actual = [str(x) for x in argv]
        result = subprocess.run(actual, capture_output=True, timeout=60)
        (work / (name + ".stdout")).write_bytes(result.stdout)
        (work / (name + ".stderr")).write_bytes(result.stderr)
        commands.append({"name": name, "argv": actual, "exit_code": result.returncode,
                         "stdout_sha256": sha(result.stdout), "stderr_sha256": sha(result.stderr)})
        json_file(work / "commands.json", commands)
        print(json.dumps({"command": name, "exit_code": result.returncode}), flush=True)
        if result.returncode != status:
            raise RuntimeError("command failed: " + name)

    run("compiler-identity", [cc, "--version"])
    common = [cc, "-std=gnu11", "-O2", "-mcpu=cortex-a57", "-mno-outline-atomics",
              "-Wall", "-Wextra", "-DEGL_NO_PLATFORM_SPECIFIC_TYPES=1",
              "-DGL_GLEXT_PROTOTYPES=1", "-DEGL_EGLEXT_PROTOTYPES=1", "-DNVGLDEMO_HAS_DEVICE=1"]
    common += ["-I" + str(p) for p in [gles, egl / "include", drm / "include",
                drm / "include/libdrm", nv, exo, skr / "include", skr / "tools/virgl",
                virgl / "dependencies/usr/include", upstream / "src", virgl / "build/src"]]
    # Same compatibility include as qualified v5. Original MIT sample and
    # public DRM headers are unchanged; remove the new stdbool macros only.
    compat = work / "native-drm-headers-compat.h"
    compat.write_text("#include <xf86drmMode.h>\n#undef bool\n#undef true\n#undef false\n")
    objects = []
    for name in ["nvgldemo_main", "nvgldemo_parse", "nvgldemo_shader", "nvgldemo_math",
                 "nvgldemo_texture", "nvgldemo_socket", "nvgldemo_os_posix",
                 "nvgldemo_preswap", "nvgldemo_cqueue", "nvgldemo_win_egldevice"]:
        output = obj / (name + ".o")
        prefix = ["-include", compat] if name == "nvgldemo_win_egldevice" else []
        run("compile-" + name, common + prefix + ["-c", nv / (name + ".c"), "-o", output])
        objects.append(output)
    for name, folder in [("native-output-device", exo), ("native-virgl-presenter", exo),
                         ("native-presenter-geometry", exo), ("native-virgl-presenter-probe", exo),
                         ("egl_device", skr / "tools/virgl"), ("virtio_gpu_virgl", skr / "tools/virgl")]:
        output = obj / (name + ".o")
        run("compile-" + name, common + ["-Werror", "-c", folder / (name + ".c"), "-o", output])
        objects.append(output)
    runtime = work / "runtime"
    runtime.mkdir()
    binary = runtime / "native-virgl-presenter-probe"
    er, vr = egl / "runtime", virgl / "runtime"
    libraries = [vr / "lib/libvirglrenderer.so.1", vr / "lib/libepoxy.so.0",
                 er / "lib/libEGL.so.1", er / "lib/libGLESv2.so.2",
                 "-Wl,-rpath-link," + str(vr / "lib"), "-Wl,-rpath-link," + str(er / "lib"),
                 "-ldl", "-lm", "-pthread"]
    run("link-probe", [cc] + objects + libraries + ["-o", binary])
    run("elf-headers", ["aarch64-linux-gnu-readelf", "-h", "-d", binary])
    qemu = ["qemu-aarch64", "-cpu", "cortex-a57", er / "lib/ld-linux-aarch64.so.1",
            "--inhibit-cache", "--library-path", str(vr / "lib") + ":" + str(er / "lib")]
    run("loader-list", qemu + ["--list", binary])
    run("cli-help", qemu + [binary, "--help"])
    run("cli-refuse-implicit-run", qemu + [binary], 2)
    run("cli-require-readback", qemu + [binary, "--run-native", "--gles"], 2)
    run("cli-refuse-software", qemu + [binary, "--allow-software-for-testing"], 2)
    launcher = """#!/bin/sh
set -eu
test "$#" -ge 2
probe_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
egl_dir=$1
virgl_dir=$2
shift 2
case "$egl_dir:$virgl_dir" in /*:/*) ;; *) exit 2;; esac
unset LD_PRELOAD LD_AUDIT
export __EGL_VENDOR_LIBRARY_FILENAMES="$egl_dir/nvidia.json"
exec "$egl_dir/lib/ld-linux-aarch64.so.1" --inhibit-cache --library-path "$virgl_dir/lib:$egl_dir/lib" "$probe_dir/native-virgl-presenter-probe" "$@"
"""
    (runtime / "run-native-virgl-presenter.sh").write_text(launcher)
    (runtime / "run-native-virgl-presenter.sh").chmod(0o755)
    (runtime / "sources.tar.gz").write_bytes(source_bytes)
    (runtime / "nvgldemo-mit-sources-v1.tgz").write_bytes(nv_bytes)
    (runtime / "libdrm-headers-only-v1.tgz").write_bytes(drm_bytes)
    shutil.copyfile(__file__, runtime / Path(__file__).name)
    files = [{"path": p.relative_to(runtime).as_posix(), "bytes": p.stat().st_size,
              "sha256": sha(p.read_bytes())} for p in sorted(runtime.rglob("*")) if p.is_file()]
    manifest = {"schema": "p1-native-virgl-presenter-probe-arm64-v1", "source": provenance,
                "compiler": {"path": cc, "sha256": sha(Path(cc).read_bytes())},
                "qualified_manifests": {"egl": EGL_MANIFEST, "virgl": VIRGL_MANIFEST, "native_v5": NVGL_MANIFEST},
                "original_mit_nvgldemo_modified": False, "guest_modified": False,
                "gpu_or_display_executed_by_builder": False, "qemu_scope": "loader and CLI only",
                "commands": commands, "files": files}
    json_file(runtime / "MANIFEST.json", manifest)
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for path in sorted(runtime.iterdir()):
            data = path.read_bytes()
            entry = tarfile.TarInfo(path.name)
            entry.size = len(data)
            entry.mode = 0o755 if os.access(path, os.X_OK) else 0o644
            entry.mtime = 0
            archive.addfile(entry, io.BytesIO(data))
    data = gzip.compress(buffer.getvalue(), compresslevel=9, mtime=0)
    archive_path = work / "native-presenter-arm64-addon.tar.gz"
    archive_path.write_bytes(data)
    receipt = {"archive": str(archive_path), "bytes": len(data), "sha256": sha(data),
               "binary_bytes": binary.stat().st_size, "binary_sha256": sha(binary.read_bytes()),
               "source_archive_sha256": sha(source_bytes),
               "manifest_sha256": sha((runtime / "MANIFEST.json").read_bytes()),
               "physical_execution": False}
    json_file(work / "bundle-receipt.json", receipt)
    print(json.dumps(receipt), flush=True)


if __name__ == "__main__":
    main()
