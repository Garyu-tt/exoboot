#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the original pinned Ubuntu Base with a separate diagnostic init.

No extraction, guest source edits, package installation or network operation.
The original usrmerge symlinks, file bytes and hardlink groups are preserved.
This base does not contain systemd or KDE; those require normal stock packages.
"""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import stat
import tarfile

ROOTFS_SHA = "e77b6f10c2590cef872b33ee9f635a0e3fd1f57fb074c0e52b5c7f56147a0c86"
RESCUE_SHA = "993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333"
IMAGE_NAME = "initramfs-p1-ubuntu-24.04.5-amd64.cpio.gz"
INIT = b"""#!/p1/busybox sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root TERM=vt100 LC_ALL=C PS1='skrillex-ubuntu# '
exec </dev/console >/dev/console 2>&1
failures=0
/p1/busybox mount -t devtmpfs devtmpfs /dev || failures=1
/p1/busybox mkdir -p /dev/pts || failures=1
/p1/busybox mount -t proc proc /proc || failures=1
/p1/busybox mount -t sysfs sysfs /sys || failures=1
/p1/busybox mount -t devpts devpts /dev/pts || failures=1
probe() {
    stage="$1"; shift
    printf 'P1:UBUNTU %s-begin\\n' "$stage"
    "$@"
    result=$?
    printf 'P1:UBUNTU %s-exit=%s\\n' "$stage" "$result"
    [ "$result" = 0 ] || failures=1
}
printf 'P1:UBUNTU original distribution userspace begin\\n'
probe release /usr/bin/cat /etc/os-release
probe architecture /usr/bin/uname -m
probe libc /usr/bin/getconf GNU_LIBC_VERSION
probe apt-version /usr/bin/apt --version
probe package-versions /usr/bin/dpkg-query -W libc6 apt ubuntu-keyring
if [ "$failures" = 0 ]; then
    printf 'P1:UBUNTU local-userspace PASS\\n'
else
    printf 'P1:UBUNTU local-userspace FAIL\\n'
fi
printf 'P1:UBUNTU systemd KDE GPU network remain unqualified\\n'
cd /root || cd /
while :; do
    /p1/busybox setsid /p1/busybox cttyhack /usr/bin/bash --noprofile --norc -i
    printf 'P1:UBUNTU original bash exited; static rescue\\n'
    /p1/busybox setsid /p1/busybox cttyhack /p1/busybox sh -i
    /p1/busybox sleep 1
done
"""


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def canonical(name):
    require("\0" not in name, "NUL in archive path")
    p = PurePosixPath(name)
    require(not p.is_absolute() and ".." not in p.parts, "unsafe archive path")
    require(len(str(p).encode()) <= 4096, "excessive archive path")
    return str(p)


def read_distribution(archive):
    tree = {}
    total = 0
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        require(len(tar.getmembers()) <= 50000, "excessive archive member count")
        for member in tar:
            name = canonical(member.name)
            if name == ".":
                require(member.isdir(), "invalid archive root")
                continue
            require(name not in tree, "duplicate archive path")
            require(0 <= member.uid < 1 << 32 and 0 <= member.gid < 1 << 32,
                    "invalid owner")
            require(not any(k.startswith("SCHILY.xattr.") for k in member.pax_headers),
                    "newc cannot preserve supplied extended attributes")
            e = {"mode": member.mode & 0o7777, "uid": member.uid, "gid": member.gid,
                 "mtime": int(member.mtime), "major": 0, "minor": 0,
                 "data": b"", "origin": "official-ubuntu-base"}
            if member.isdir():
                e["mode"] |= stat.S_IFDIR
            elif member.issym():
                require("\0" not in member.linkname, "NUL in symlink")
                e["mode"] |= stat.S_IFLNK
                e["data"] = member.linkname.encode()
            elif member.islnk():
                e["mode"] |= stat.S_IFREG
                e["hardlink_to"] = canonical(member.linkname)
            elif member.isfile():
                e["mode"] |= stat.S_IFREG
                require(0 <= member.size <= 64 * 1024**2, "excessive member size")
                e["data"] = tar.extractfile(member).read()
                require(len(e["data"]) == member.size, "truncated archive member")
            else:
                raise ValueError("unsupported member type: " + name)
            total += len(e["data"])
            require(total <= 512 * 1024**2, "archive exceeds RAM input bound")
            tree[name] = e
    for name, e in tree.items():
        for parent in PurePosixPath(name).parents:
            if str(parent) != ".":
                require(str(parent) in tree and stat.S_ISDIR(tree[str(parent)]["mode"]),
                        "parent missing or not a directory")
        if "hardlink_to" not in e:
            continue
        target = e["hardlink_to"]
        seen = {name}
        while True:
            require(target not in seen and target in tree, "cyclic or missing hardlink target")
            seen.add(target)
            original = tree[target]
            require(stat.S_ISREG(original["mode"]), "hardlink target is not a regular file")
            if "hardlink_to" not in original:
                break
            target = original["hardlink_to"]
        require(all(e[k] == original[k] for k in ("mode", "uid", "gid", "mtime")),
                "hardlink metadata disagrees with its inode")
        e["hardlink_root"] = target
        e["data"] = original["data"]
    return tree


def add(tree, name, mode, data=b"", major=0, minor=0):
    require(name not in tree, "refusing to replace original distribution path: " + name)
    tree[name] = {"mode": mode, "uid": 0, "gid": 0, "mtime": 0,
                  "major": major, "minor": minor, "data": data,
                  "origin": "p1-diagnostic-overlay"}


def pad(data, alignment):
    return data + bytes(-len(data) % alignment)


def entry(name, inode, e, *, nlink=1, data=None):
    payload = e["data"] if data is None else data
    encoded = name.encode() + b"\0"
    fields = (inode, e["mode"], e["uid"], e["gid"], nlink,
              e["mtime"], len(payload), 0, 0, e["major"], e["minor"], len(encoded), 0)
    require(all(0 <= n < 1 << 32 for n in fields), "cpio field outside newc range")
    return pad(b"070701" + b"".join(f"{n:08x}".encode() for n in fields) + encoded, 4) + pad(payload, 4)


def pack(tree):
    ordered = sorted(tree)
    inodes = {name: index for index, name in enumerate(ordered, 1)}
    groups = {}
    for name, e in tree.items():
        if "hardlink_root" in e:
            root = e["hardlink_root"]
            groups.setdefault(root, {root}).add(name)
    membership = {name: (root, sorted(members)) for root, members in groups.items() for name in members}
    output = io.BytesIO()
    for name in ordered:
        e = tree[name]
        if name in membership:
            root, members = membership[name]
            # Linux newc links entries with a shared inode; data appears once,
            # on the last member, as in ordinary cpio output.
            output.write(entry(name, inodes[root], e, nlink=len(members),
                               data=e["data"] if name == members[-1] else b""))
        else:
            output.write(entry(name, inodes[name], e, nlink=2 if stat.S_ISDIR(e["mode"]) else 1))
    trailer = {"mode": 0, "uid": 0, "gid": 0, "mtime": 0, "major": 0, "minor": 0, "data": b""}
    output.write(entry("TRAILER!!!", 0, trailer))
    return pad(output.getvalue(), 512)


def build(rootfs, rescue, output):
    archive, busybox = rootfs.read_bytes(), rescue.read_bytes()
    require(sha(archive) == ROOTFS_SHA, "original Ubuntu Base checksum mismatch")
    require(sha(busybox) == RESCUE_SHA, "rescue differs from accepted S27")
    tree = read_distribution(archive)
    count = len(tree)
    require(b'VERSION_ID="24.04"' in tree["usr/lib/os-release"]["data"], "unexpected distribution")
    require(tree["bin"]["data"] == b"usr/bin", "unexpected usrmerge layout")
    for name, mode, data in (("p1", 0o40755, b""), ("p1/busybox", 0o100755, busybox),
                             ("init", 0o100755, INIT)):
        add(tree, name, mode, data)
    if "dev/pts" not in tree:
        add(tree, "dev/pts", 0o40755)
    for name, mode, major, minor in (("console", 0o20600, 5, 1), ("null", 0o20666, 1, 3),
                                    ("tty", 0o20666, 5, 0), ("ttyS0", 0o20600, 4, 64)):
        add(tree, "dev/" + name, mode, major=major, minor=minor)
    cpio = pack(tree)
    buffer = io.BytesIO()
    with gzip.GzipFile(filename="", fileobj=buffer, mode="wb", mtime=0, compresslevel=9) as f:
        f.write(cpio)
    image = buffer.getvalue()
    manifest = {"schema": "p1-original-ubuntu-base-image-v1", "distribution": "Ubuntu Base 24.04.5 amd64",
        "source": {"file": rootfs.name, "bytes": len(archive), "sha256": sha(archive),
                   "official_checksum_checked": True, "signature_verified": False},
        "recipe_sha256": sha(Path(__file__).read_bytes()), "rescue_busybox_sha256": sha(busybox),
        "distribution_members_preserved": count, "distribution_bytes_changed": False,
        "hardlink_groups_preserved": sorted({e["hardlink_root"] for e in tree.values() if "hardlink_root" in e}),
        "guest_execution": False, "physical_execution": False, "systemd_installed": False,
        "kde_installed": False, "network_download_in_guest": False,
        "image": {"file": IMAGE_NAME, "bytes": len(image), "sha256": sha(image)},
        "cpio": {"bytes": len(cpio), "sha256": sha(cpio)},
        "entries": [{"name": name, **{k: v for k, v in e.items() if k != "data"},
                     "bytes": len(e["data"]), "sha256": sha(e["data"])} for name, e in sorted(tree.items())]}
    output.mkdir()
    (output / IMAGE_NAME).write_bytes(image)
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps({k: v for k, v in manifest.items() if k != "entries"}, indent=2))
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rootfs", type=Path, required=True)
    parser.add_argument("--rescue-busybox", type=Path, required=True)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.rootfs, args.rescue_busybox, args.output)


if __name__ == "__main__":
    main()
