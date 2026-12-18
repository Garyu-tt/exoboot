#!/usr/bin/env python3
"""Export only immutable Git objects used by the native presenter probe."""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tarfile


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--exoboot", type=Path, required=True)
    p.add_argument("--exoboot-ref", required=True)
    p.add_argument("--skrillex", type=Path, required=True)
    p.add_argument("--skrillex-ref", required=True)
    p.add_argument("--output", type=Path, required=True)
    args = p.parse_args()
    native = ["native-virgl-presenter-probe.c", "native-virgl-presenter.c",
              "native-virgl-presenter.h", "native-output-device.c", "native-output-device.h",
              "native-presenter-geometry.c", "native-presenter-geometry.h",
              "build_native_virgl_presenter_probe.py", "export_native_presenter_probe_sources.py"]
    data = {}
    files = []
    repositories = {}
    for label, root, ref in [("exoboot", args.exoboot, args.exoboot_ref),
                              ("skrillex", args.skrillex, args.skrillex_ref)]:
        def git(*argv):
            return subprocess.check_output(["git", "-C", str(root), *argv])
        commit = git("rev-parse", "--verify", ref + "^{commit}").decode().strip()
        tree = git("rev-parse", commit + "^{tree}").decode().strip()
        repositories[label] = {"commit": commit, "tree": tree}
        if label == "exoboot":
            names = ["tools/p1/" + name for name in native]
        else:
            names = git("ls-tree", "-r", "--name-only", commit, "include/skrillex").decode().splitlines()
            names += ["tools/virgl/" + name for name in
                      ["virtio_gpu_virgl.c", "virtio_gpu_virgl.h", "egl_device.c", "egl_device.h"]]
        for name in sorted(names):
            content = git("show", commit + ":" + name)
            path = label + "/" + name
            data[path] = content
            files.append({"path": path, "bytes": len(content),
                          "sha256": hashlib.sha256(content).hexdigest(),
                          "git_blob": git("rev-parse", commit + ":" + name).decode().strip()})
    manifest = {"schema": "p1-native-presenter-source-v1", "repositories": repositories,
                "immutable_git_objects_only": True, "files": files}
    data["source-manifest.json"] = (json.dumps(manifest, indent=2) + "\n").encode()
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for name, content in sorted(data.items()):
            entry = tarfile.TarInfo(name)
            entry.size = len(content)
            entry.mode = 0o644
            entry.mtime = 0
            archive.addfile(entry, io.BytesIO(content))
    compressed = gzip.compress(buffer.getvalue(), compresslevel=9, mtime=0)
    with args.output.open("xb") as output:
        output.write(compressed)
    print(json.dumps({"path": str(args.output), "bytes": len(compressed),
                      "sha256": hashlib.sha256(compressed).hexdigest(), "repositories": repositories}))


if __name__ == "__main__":
    main()
