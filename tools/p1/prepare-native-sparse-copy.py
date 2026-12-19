#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Extract the original ARM64 GNU dd from already cached, signed Ubuntu indices.

This prepares a private host utility. It does not install packages, mutate the
guest image, open a device, or copy an image to physical hardware.
"""
import argparse
import hashlib
import importlib.util
import io
import json
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tarfile
import lzma


def digest(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--metadata", required=True, type=Path)
    parser.add_argument("--verification-root", required=True, type=Path)
    parser.add_argument("--native-runtime", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    # Reuse the signed-package reader and ELF dependency parser already used
    # for the native network runtime; no second package or ELF implementation.
    helper = Path(__file__).with_name("prepare-native-network-tools.py")
    spec = importlib.util.spec_from_file_location("native_network_recipe", helper)
    network = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(network)
    out = args.output.resolve()
    out.mkdir(exist_ok=False)
    meta = out / "metadata"
    meta.mkdir()
    runtime = out / "runtime"
    (runtime / "bin").mkdir(parents=True)
    keyring = meta / "ubuntu-archive-keyring.gpg"
    shutil.copyfile(args.metadata / keyring.name, keyring)
    library = args.verification_root.resolve() / "usr/lib/x86_64-linux-gnu"
    verifier = [str(library / "ld-linux-x86-64.so.2"), "--inhibit-cache",
                "--library-path", str(library),
                str(args.verification_root.resolve() / "usr/bin/gpgv")]
    indices = []
    selected = None
    for pocket in network.POCKETS:
        release = meta / (pocket + ".InRelease")
        index = meta / (pocket + ".Packages.xz")
        shutil.copyfile(args.metadata / release.name, release)
        shutil.copyfile(args.metadata / index.name, index)
        check = subprocess.run(verifier + ["--status-fd=1", "--keyring",
                               str(keyring), str(release)], capture_output=True, timeout=30)
        (meta / (pocket + ".signature.stdout")).write_bytes(check.stdout)
        (meta / (pocket + ".signature.stderr")).write_bytes(check.stderr)
        if check.returncode or b"VALIDSIG F6ECB3762474EDA9D21B7022871920D1991BC93C" not in check.stdout:
            raise ValueError("cached Ubuntu release signature rejected")
        expected = None
        section = False
        for line in release.read_text().splitlines():
            if line == "SHA256:":
                section = True
                continue
            if section and not line.startswith(" "):
                break
            parts = line.split()
            if section and len(parts) == 3 and parts[2] == "main/binary-arm64/Packages.xz":
                expected = (parts[0], int(parts[1]))
        packed = index.read_bytes()
        if (digest(packed), len(packed)) != expected:
            raise ValueError("cached index does not match signed release")
        indices.append({"pocket": pocket, "release_sha256": digest(release.read_bytes()),
                        "index_sha256": digest(packed), "index_bytes": len(packed)})
        for block in lzma.decompress(packed).decode().split("\n\n"):
            entry = network.fields(block)
            if entry.get("Package") != "coreutils" or entry.get("Architecture") != "arm64":
                continue
            if selected and subprocess.run(["dpkg", "--compare-versions", entry["Version"],
                                             "le", selected["Version"]]).returncode == 0:
                continue
            selected = dict(entry, pocket=pocket)
    if not selected:
        raise ValueError("signed ARM64 coreutils entry absent")
    relative = PurePosixPath(selected["Filename"])
    if relative.is_absolute() or ".." in relative.parts or relative.parts[0] != "pool":
        raise ValueError("unsafe signed package path")
    package = out / relative.name
    package_bytes = network.get(network.BASE + str(relative), package, 8 * 1024 * 1024)
    if (digest(package_bytes), len(package_bytes)) != (selected["SHA256"], int(selected["Size"])):
        raise ValueError("original coreutils package checksum mismatch")
    unpack = subprocess.run(["dpkg-deb", "--fsys-tarfile", str(package)],
                            capture_output=True, timeout=30, check=True)
    with tarfile.open(fileobj=io.BytesIO(unpack.stdout)) as archive:
        files = {PurePosixPath(m.name.removeprefix("./")): m
                 for m in archive if m.isfile()}
        choices = [p for p in files if p.as_posix() in ("bin/dd", "usr/bin/dd")]
        if len(choices) != 1:
            raise ValueError("original dd member ambiguous")
        original = archive.extractfile(files[choices[0]]).read()
        needed, soname = network.elf_info(original)
        if soname or set(needed) != {"libc.so.6", "ld-linux-aarch64.so.1"}:
            raise ValueError("review required for unexpected dd dependency closure")
        copyright_path = PurePosixPath("usr/share/doc/coreutils/copyright")
        (runtime / "coreutils.copyright").write_bytes(archive.extractfile(files[copyright_path]).read())
    binary = runtime / "bin/dd"
    binary.write_bytes(original)
    binary.chmod(0o755)
    native_manifest_path = args.native_runtime / "MANIFEST.json"
    native_manifest = json.loads(native_manifest_path.read_text())
    native_files = {f["path"]: f for f in native_manifest["files"]}
    libraries = {}
    for name in ("ld-linux-aarch64.so.1", "libc.so.6"):
        data = (args.native_runtime / "lib" / name).read_bytes()
        network.elf_info(data)
        expected = native_files["lib/" + name]
        if (len(data), digest(data)) != (expected["bytes"], expected["sha256"]):
            raise ValueError("existing native library no longer matches its manifest")
        libraries[name] = {"bytes": len(data), "sha256": digest(data)}
    record = {"schema": "p1-original-native-sparse-copy-v1",
              "recipe_sha256": digest(Path(__file__).read_bytes()),
              "network_recipe_sha256": digest(helper.read_bytes()),
              "keyring_sha256": digest(keyring.read_bytes()), "indices": indices,
              "package": {k: selected[k] for k in
                          ("Package", "Version", "Architecture", "Filename", "Size", "SHA256", "pocket")},
              "binary": {"path": "bin/dd", "member": str(choices[0]),
                         "bytes": len(original), "sha256": digest(original), "needed": needed},
              "existing_native_libraries": libraries,
              "existing_native_manifest_sha256": digest(native_manifest_path.read_bytes()),
              "package_installed": False, "guest_modified": False,
              "qemu_control": "pending", "physical_control": "pending"}
    write_json(runtime / "MANIFEST.json", record)
    print(json.dumps(record), flush=True)


if __name__ == "__main__":
    main()
