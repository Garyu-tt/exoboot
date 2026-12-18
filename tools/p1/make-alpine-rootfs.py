#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Package the pinned official x86-64 Alpine minirootfs as a RAM boot input.

Preserves every distribution file, symlink, permission and owner from the source
archive. Adds a static diagnostic /init, S27 rescue BusyBox and console nodes.
The builder performs no network access, package install, host mount or physical
operation. The explicit network probe option adds guest DHCP/repository checks.
"""
import argparse
import gzip
import hashlib
import io
import json
import re
from pathlib import Path, PurePosixPath
import stat
import tarfile

ALPINE_SHA = "b1382140c8e6c1b83d2aa7a1e2f1ea96d049110e9e75f79ea64af63ec0fa5a53"
BUSYBOX_SHA = "993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333"
IMAGE_NAME = "initramfs-p1-alpine-3.25.1-x86_64.cpio.gz"
INIT = b"""#!/p1/busybox sh
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
export HOME=/root TERM=vt100 LC_ALL=C PS1='skrillex-alpine# '
exec </dev/console >/dev/console 2>&1
if /p1/busybox mount -t devtmpfs devtmpfs /dev; then
    printf 'P1:ALPINE devtmpfs-mounted\\n'
else
    printf 'P1:ALPINE devtmpfs-mount FAIL\\n'
fi
/p1/busybox mkdir -p /dev/pts || echo 'P1:ALPINE devpts-directory FAIL'
/p1/busybox mount -t proc proc /proc || echo 'P1:ALPINE proc-mount FAIL'
/p1/busybox mount -t sysfs sysfs /sys || echo 'P1:ALPINE sysfs-mount FAIL'
/p1/busybox mount -t devpts devpts /dev/pts || echo 'P1:ALPINE devpts-mount FAIL'
printf 'P1:ALPINE begin unmodified distribution userspace\\n'
failed=0
printf 'P1:ALPINE release-begin\\n'
/bin/cat /etc/alpine-release
status=$?
printf 'P1:ALPINE release-exit=%s\\n' "$status"
[ "$status" = 0 ] || failed=1
printf 'P1:ALPINE uname-begin\\n'
/bin/busybox uname -m
status=$?
printf 'P1:ALPINE uname-exit=%s\\n' "$status"
[ "$status" = 0 ] || failed=1
printf 'P1:ALPINE apk-version-begin\\n'
/sbin/apk --version
status=$?
printf 'P1:ALPINE apk-version-exit=%s\\n' "$status"
[ "$status" = 0 ] || failed=1
printf 'P1:ALPINE installed-packages-begin\\n'
/sbin/apk --no-network info
status=$?
printf 'P1:ALPINE installed-packages-exit=%s\\n' "$status"
[ "$status" = 0 ] || failed=1
if [ "$failed" = 0 ]; then
    printf 'P1:ALPINE local-userspace PASS\\n'
else
    printf 'P1:ALPINE local-userspace FAIL\\n'
fi
printf 'P1:ALPINE network package-download graphics GPU remain unqualified\\n'
cd /root || cd /
while :; do
    /p1/busybox setsid /p1/busybox cttyhack /bin/sh -i
    printf 'P1:ALPINE distribution shell exited; entering static rescue\\n'
    /p1/busybox setsid /p1/busybox cttyhack /p1/busybox sh -i
    /p1/busybox sleep 1
done
"""


BLOCK_PROBE = b"""#!/p1/busybox sh
fail() { printf 'P1BLK-FAIL:@NONCE@ stage=%s\\n' "$1"; exit 1; }
printf 'P1BLK-BEGIN:@NONCE@\\n'
[ -b /dev/vda ] || fail missing-vda
/bin/busybox mkdir -p /mnt/p1 || fail mkdir
/bin/busybox mount -t ext4 -o ro,noload /dev/vda /mnt/p1 || fail mount-initial-ro
expected="$(/p1/busybox printf 'P1 isolated ext4 fixture\\nUUID=8f40a6a7-43c6-40df-8fe1-000000000001\\n')"
actual="$(/bin/busybox cat /mnt/p1/identity.txt)" || fail read-identity
[ "$actual" = "$expected" ] || fail wrong-fixture
read value < /mnt/p1/input.txt || fail read-input
[ "$value" = 197 ] || fail wrong-input
printf 'P1BLK-INPUT:@NONCE@ value=%s\\n' "$value"
/bin/busybox umount /mnt/p1 || fail unmount-initial
/bin/busybox mount -t ext4 -o rw /dev/vda /mnt/p1 || fail mount-rw
[ ! -e /mnt/p1/result-@NONCE@.txt ] || fail result-already-exists
printf '%s\\n' "$((value * 3 + 19))" > /mnt/p1/result-@NONCE@.txt || fail write
/bin/busybox sync || fail sync
/bin/busybox umount /mnt/p1 || fail unmount-write
/bin/busybox mount -t ext4 -o ro,noload /dev/vda /mnt/p1 || fail remount-ro
printf 'P1BLK-READBACK:@NONCE@\\n'
/bin/busybox cat /mnt/p1/result-@NONCE@.txt || fail readback
/bin/busybox sha256sum /mnt/p1/result-@NONCE@.txt || fail readback-hash
/bin/busybox umount /mnt/p1 || fail unmount-readback
printf 'P1BLK-END:@NONCE@\\n'
"""


NETWORK_PROBE = b"""#!/p1/busybox sh
fail() { printf 'P1NET-FAIL:@NONCE@ stage=%s\\n' "$1"; exit 1; }
printf 'P1NET-BEGIN:@NONCE@\\n'
[ -e /sys/class/net/eth0/address ] || fail missing-eth0
/bin/busybox cat /sys/class/net/eth0/address || fail mac
/bin/date -u '+P1NET-UTC:%Y-%m-%dT%H:%M:%SZ' || fail date
/sbin/ip link set eth0 up || fail link-up
/sbin/udhcpc -f -q -n -t 3 -T 3 -i eth0 -s /usr/share/udhcpc/default.script || fail dhcp
/sbin/ip -4 addr show dev eth0 || fail address
/sbin/ip -4 route show || fail routes
/bin/busybox cat /etc/resolv.conf || fail resolver-config
printf 'P1NET-DHCP:@NONCE@\\n'
/usr/bin/nslookup cdn.alpinelinux.org || fail dns
printf 'P1NET-DNS:@NONCE@\\n'
/bin/busybox cat /etc/apk/repositories || fail repositories
# Original APK defaults retain HTTPS certificate and signed repository checks.
/sbin/apk update || fail verified-repository-index
printf 'P1NET-HTTPS-INDEX:@NONCE@\\n'
/bin/busybox mkdir -p /run/p1-packages || fail download-directory
/sbin/apk fetch --output /run/p1-packages ca-certificates || fail package-fetch
set -- /run/p1-packages/ca-certificates-*.apk
[ "$#" = 1 ] && [ -s "$1" ] || fail missing-package
/bin/busybox sha256sum "$1" || fail package-hash
printf 'P1NET-PACKAGE:@NONCE@\\n'
printf 'P1NET-END:@NONCE@\\n'
"""


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def canonical(name):
    require("\0" not in name, "NUL in archive path")
    path = PurePosixPath(name)
    require(not path.is_absolute() and ".." not in path.parts, "unsafe archive path")
    result = str(path)
    require(len(result.encode("utf-8")) <= 4096, "excessive archive path")
    return result


def read_distribution(archive):
    """Inspect bytes without extracting any supplied archive path on the host."""
    tree = {}
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        require(len(tar.getmembers()) <= 50000, "excessive archive member count")
        total = 0
        for member in tar:
            name = canonical(member.name)
            if name == ".":
                require(member.isdir(), "invalid archive root")
                continue
            require(name not in tree, "duplicate archive path: " + name)
            require(member.uid >= 0 and member.gid >= 0 and
                    member.uid < 1 << 32 and member.gid < 1 << 32, "invalid owner")
            mode = member.mode & 0o7777
            if member.isdir():
                mode |= stat.S_IFDIR
                data = b""
            elif member.issym():
                mode |= stat.S_IFLNK
                require("\0" not in member.linkname, "NUL in symlink")
                data = member.linkname.encode("utf-8")
            elif member.isfile():
                mode |= stat.S_IFREG
                require(0 <= member.size <= 64 * 1024**2, "excessive member size")
                data = tar.extractfile(member).read()
                require(len(data) == member.size, "truncated archive member")
            else:
                raise ValueError("unsupported archive member type: " + name)
            total += len(data)
            require(total <= 512 * 1024**2, "archive content exceeds RAM-input bound")
            tree[name] = {"mode": mode, "uid": member.uid, "gid": member.gid,
                          "mtime": int(member.mtime), "data": data, "major": 0, "minor": 0,
                          "origin": "official-alpine-minirootfs"}
    # No member can traverse a non-directory when the kernel unpacks it.
    for name in tree:
        for parent in PurePosixPath(name).parents:
            if str(parent) == ".":
                continue
            require(str(parent) in tree and stat.S_ISDIR(tree[str(parent)]["mode"]),
                    "archive parent is missing or not a directory: " + str(parent))
    return tree


def add(tree, name, mode, data=b"", major=0, minor=0):
    require(name not in tree, "refusing to replace distribution path: " + name)
    tree[name] = {"mode": mode, "uid": 0, "gid": 0, "mtime": 0, "data": data,
                  "major": major, "minor": minor, "origin": "p1-diagnostic-overlay"}


def pad(data, alignment):
    return data + bytes(-len(data) % alignment)


def entry(name, inode, e):
    encoded = name.encode("utf-8") + b"\0"
    fields = (inode, e["mode"], e["uid"], e["gid"], 2 if stat.S_ISDIR(e["mode"]) else 1,
              e["mtime"], len(e["data"]), 0, 0, e["major"], e["minor"], len(encoded), 0)
    require(all(0 <= x < 1 << 32 for x in fields), "cpio field outside newc range")
    header = b"070701" + b"".join(f"{x:08x}".encode() for x in fields)
    return pad(header + encoded, 4) + pad(e["data"], 4)


def build(rootfs, rescue, output, block_nonce=None, network_nonce=None):
    require(block_nonce is None or re.fullmatch(r"[0-9a-f]{32}", block_nonce), "block nonce must be 32 lowercase hex characters")
    require(network_nonce is None or re.fullmatch(r"[0-9a-f]{32}", network_nonce), "network nonce must be 32 lowercase hex characters")
    archive, busybox = rootfs.read_bytes(), rescue.read_bytes()
    require(sha(archive) == ALPINE_SHA, "official Alpine source checksum mismatch")
    require(sha(busybox) == BUSYBOX_SHA, "static rescue BusyBox differs from S27")
    tree = read_distribution(archive)
    distribution_count = len(tree)
    require(tree["etc/alpine-release"]["data"] == b"3.25.1\n", "unexpected distribution version")
    require("init" not in tree and "p1" not in tree, "overlay path collision")
    add(tree, "p1", 0o40755)
    add(tree, "p1/busybox", 0o100755, busybox)
    init = INIT
    if block_nonce is not None:
        add(tree, "p1/block-test.sh", 0o100755, BLOCK_PROBE.replace(b"@NONCE@", block_nonce.encode("ascii")))
        anchor = b"printf 'P1:ALPINE begin unmodified distribution userspace"
        init = init.replace(anchor, b'/p1/busybox sh /p1/block-test.sh\nprintf "P1:ALPINE block-exit=%s\\n" "$?"\n' + anchor)
    if network_nonce is not None:
        add(tree, "p1/network-test.sh", 0o100755, NETWORK_PROBE.replace(b"@NONCE@", network_nonce.encode("ascii")))
        anchor = b"printf 'P1:ALPINE network package-download graphics GPU remain unqualified\\n'"
        require(init.count(anchor) == 1, "network init insertion anchor missing")
        init = init.replace(anchor, b'/p1/busybox sh /p1/network-test.sh\nprintf "P1:ALPINE network-exit=%s\\n" "$?"\n'
                            b"printf 'P1:ALPINE stock-kernel physical graphics GPU remain unqualified\\n'")
    add(tree, "init", 0o100755, init)
    if "dev/pts" not in tree:
        add(tree, "dev/pts", 0o40755)
    for name, mode, major, minor in (("console", 0o20600, 5, 1), ("null", 0o20666, 1, 3),
                                    ("tty", 0o20666, 5, 0), ("ttyS0", 0o20600, 4, 64)):
        add(tree, "dev/" + name, mode, major=major, minor=minor)
    cpio = b"".join(entry(name, i, e) for i, (name, e) in enumerate(sorted(tree.items()), 1))
    trailer = {"mode": 0, "uid": 0, "gid": 0, "mtime": 0, "data": b"", "major": 0, "minor": 0}
    cpio = pad(cpio + entry("TRAILER!!!", 0, trailer), 512)
    buffer = io.BytesIO()
    with gzip.GzipFile(filename="", fileobj=buffer, mode="wb", mtime=0, compresslevel=9) as f:
        f.write(cpio)
    image = buffer.getvalue()
    manifest = {"schema": "p1-alpine-rootfs-image-v1", "distribution": "Alpine Linux 3.25.1 x86_64",
        "source": {"file": rootfs.name, "bytes": len(archive), "sha256": sha(archive),
                   "checksum_checked": True, "signature_verified": False},
        "rescue_busybox_sha256": sha(busybox), "recipe_sha256": sha(Path(__file__).read_bytes()),
        "distribution_members_preserved": distribution_count, "distribution_bytes_changed": False,
        "guest_execution": False, "physical_execution": False,
        "package_manager_execution": False, "network_download_in_guest": False,
        "block_probe_nonce": block_nonce, "block_device": "/dev/vda" if block_nonce else None,
        "network_probe_nonce": network_nonce, "guest_network_probe_enabled": network_nonce is not None,
        "image": {"file": IMAGE_NAME, "bytes": len(image), "sha256": sha(image)},
        "cpio": {"bytes": len(cpio), "sha256": sha(cpio)},
        "entries": [{"name": name, **{k: v for k, v in e.items() if k != "data"},
                     "bytes": len(e["data"]), "sha256": sha(e["data"])}
                    for name, e in sorted(tree.items())]}
    output.mkdir()
    (output / IMAGE_NAME).write_bytes(image)
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps({k: v for k, v in manifest.items() if k != "entries"}, indent=2))
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rootfs", required=True, type=Path)
    parser.add_argument("--rescue-busybox", required=True, type=Path)
    parser.add_argument("output", type=Path, help="new output directory")
    parser.add_argument("--block-probe-nonce", help="opt-in guest I/O on the isolated fixture; 32 lowercase hex")
    parser.add_argument("--network-probe-nonce", help="opt-in guest DHCP, DNS and verified APK repository download; 32 lowercase hex")
    args = parser.parse_args()
    build(args.rootfs, args.rescue_busybox, args.output, args.block_probe_nonce, args.network_probe_nonce)


if __name__ == "__main__":
    main()
