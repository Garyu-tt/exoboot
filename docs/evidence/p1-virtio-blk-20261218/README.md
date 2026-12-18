# P1 VirtIO-blk: real guest ext4 read/write/remount

**Qualification:** the P1 kernel in these runs is a custom diagnostic kernel.
This evidence establishes the translator/device/filesystem path under that
kernel; it does not qualify a stock distribution kernel or complete guest OS.
Final P1 acceptance requires the original distribution kernel and packages.

**The standard Linux virtio-blk driver completes actual ext4 read, write, sync,
unmount, read-only remount and readback through Skrillex's existing VirtIO MMIO
backend.** This gate passes with CPU candidate `a6b32be`; the original SHUFPS
failure is preserved below. These are hosted software results; no physical
Switch operation was performed by this test. APK startup has a separate MOVD
translation blocker after the completed block gate.

## Complete hosted gate after CPU correction

The unchanged image 05 and P1 kernel were executed by exact clean runtime
`a6b32be83755ba734ef5290e33118e7c690c81bb`, tree
`4459438e18bf97fa43a972690c65eb48c73bd863`, reference executable SHA256
`69fe1a9c13cff301ba90879b3b6370eb73de08d9844081961b580a47c787f3b4`.
Its disk was a new hash-checked copy of the untouched original fixture.
All ordered block markers appeared with nonce `257a604bd141a8620188ca8c9b4e96f5`:
input `197`, computed result `610`, exact result SHA256, final unmount, END and
`block-exit=0`. The backend recorded 474112 bytes read, 81920 bytes written and
9 guest flushes. The unmodified Alpine commands then ran until the independent
APK MOVD stop. The runner exited 3 after 251.105840 seconds; that later failure
does not erase the separately completed filesystem result.

After the guest ended, independent host `debugfs` read exactly `610\n` from its
nonce-bound result file and the original `197\n` input. Read-only `e2fsck -f -n`
exited zero. The final guest disk SHA256 is
`542942e2cc9bc29dca814f71f75bb2ef5cafa05c0f1a4438158d401bedd97def`;
the original disk still has SHA256 `aa09d16805e6f39f58965c0af3e2cb3020889d4eb0e27cbc72c20ae1fd30d44c`.
The result was computed in the guest from the disk input, and no host write was
used to create or alter that result.

`reference-block-pass-a6b32be/` retains the exact launcher, strict input/source
checks, serial, runner, result and post-guest verification logs. The original
archive `reference-block-pass-a6b32be.tgz` additionally retains the full final
disk: 28919 bytes compressed, SHA256
`593a2000827ed9b2ba4ab68e139e2604e8c90e191c5c1c177dbb7da1784c00a4`.
The serial SHA256 is `b8411a534aeba3e9746780ce365741276913e97a8e57fe495700e75986b6c8a5`;
the runner SHA256 is `9982704637e849fe6a92a8f12b3936443255463aee89a491bb3c02b7ae45f663`.

## Preserved predecessor: first read and SHUFPS stop

The P1 kernel registers `virtio-mmio.0` at `0xf0000000` with IRQ 5. Its ordinary
`virtio_blk` driver exposes `/dev/vda` with 32768 512-byte sectors. Guest devtmpfs
mounts successfully. The opt-in nonce-bound script mounts ext4 read-only with
journal replay disabled, checks the fixture identity, and reads actual value
`197` from the disk. The virtual backend reports **160768 bytes read, zero bytes
written, and zero guest flushes**.

The next dynamic BusyBox `umount` stops at `0f c6 c2 00`, SHUFPS, RIP
`0x7fe85ca58d57`, after 276,914,385 retirements and 249.633664 seconds. The context
uniquely matches the unmodified official musl library at offset `0x23d57`.
The output file has not been written. The final disk SHA256 equals its initial
hash, and independent read-only fsck plus debugfs still read the original value.
This verifies the read path and identifies a CPU translation blocker for the
remaining write path; device enumeration alone was not counted as filesystem I/O.

## Pinned inputs

| Input | Identity |
|---|---|
| Runtime source | e190f7f2cedbf06c43a895f79d34b0782e6572fd |
| Hosted reference executable | SHA256 e9e751fbb68dd3538911935895e2fb7bff3d2f9d8a8c1818d5ba87c0a42b72ec |
| P1 kernel | SHA256 de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59 |
| Alpine block-test image | 3834349 bytes; SHA256 52e334f772f384a4e24788145b75d37636f248da0d7cc761cbaec48f999c84bd |
| Fresh 16 MiB ext4 disk | SHA256 aa09d16805e6f39f58965c0af3e2cb3020889d4eb0e27cbc72c20ae1fd30d44c |
| Per-image challenge | 257a604bd141a8620188ca8c9b4e96f5 |
| Guest serial | 6760 bytes; SHA256 6718ac037cfb1d32dfd2e86225481ad71181c98f10ea160d0b6bbbd1a2ada446 |
| Runner diagnostics | 6099 bytes; SHA256 893dae823a4923aa7e65ed771410df2a64fc6440f5c3a31721dc8a08bd7e22fe |

## Prepared test and independent controls

`make-block-fixture.py` creates only a new regular file, using existing e2fsprogs.
The original fixture is preserved; the guest receives a separate hash-checked
copy. No host mount, physical device, SD slot or partition table is touched.
The compressed build archive contains the full original disk, fixture files,
tool identities, build commands, read-only fsck/readback logs and image manifests.

Image 04 adds standard guest devtmpfs. Image 05 adds the optional block script
before the APK stage. The script first verifies the default fixture identity
read-only, then plans a computed write, sync, unmount, read-only remount and hash
readback. The final result must also be verified by host debugfs after the guest
ends. That complete result is not claimed here.

Separate QEMU TCG runs validate devtmpfs and the ordinary Alpine commands. A
negative test of image 05 with **no disk attached** prints the expected
`missing-vda` failure and block exit 1, then reaches the dynamic distribution
shell. Its `all_probe_markers=true` refers to this expected negative control,
not successful block I/O. The original 60-second QEMU bounds end after the shell
is idle. The actual VirtIO/ext4 result is exclusively in `first-read/`.

The existing independent APK MOVHLPS stop is retained in the Alpine evidence
packet. Running a separate block gate before APK does not modify the distribution
binaries or claim that APK's translation issue is resolved.

## Independent full block-script control in QEMU

The unchanged image 05 and P1 kernel also ran against a separate fresh fixture
copy in QEMU TCG's `microvm` machine with an ordinary VirtIO MMIO disk. All block
stages completed in order: read `197`, mount read-write, write computed `610`,
sync, unmount, mount read-only, read `610` with SHA256
`f914a3811284ffbf907a3ecc99897e430c8f401b200c67643561f3cff73e50ea`,
unmount, and `block-exit=0`. APK and the dynamic shell then passed their existing
local checks. The original 60-second bound ended the idle shell with status 124.

After QEMU ended, host `debugfs` independently read exactly `610\n` from the disk
and read-only `e2fsck -f -n` exited zero. The final disk SHA256 is
`851a77b2bf516874cb4f427a9bf9c0adbb8fb2e692b0a0b0a72f0fcd42e264bb`;
the original fixture retained its initial hash. This validates the complete
test script and kernel/filesystem path in QEMU. Skrillex's own write path still
requires its separate CPU-fixed replay.

The first two microvm controls produced no UART before their 60-second bounds.
They had disabled option ROMs while using SeaBIOS. Enabling the Linux boot option
ROM fixed the test environment; no guest or disk fixture bytes were changed.
Both attempts are retained. The corrected run also checks the actual multiline
readback marker format. `qemu-block-control/` contains the exact scripts, firmware
and tool hashes, logs and results. Its 29004-byte transport archive
`qemu-block-control.tgz` has SHA256
`7393f1adcf36ccf810ce8d51a54c1a8e4816e5a40c21ec2bbc7bbbb5c073faa3`
and additionally contains the full final disk for independent readback.

## MOVD-fixed replay preserves the completed block gate

Exact runtime `dd695d8ac60fc93ca94a46e33f37c0f932e13420` reran unchanged image 05
with another fresh copy of the original fixture. All ordered block markers
passed again. After the later APK REP RET stop, independent host `debugfs` read
exactly `610\n` and original input `197\n`; read-only `e2fsck -f -n` exited zero.
The final disk was byte-identical to the previous successful block run, SHA256
`542942e2cc9bc29dca814f71f75bb2ef5cafa05c0f1a4438158d401bedd97def`.
The original fixture remained unchanged. Backend counters were again
474112 bytes read, 81920 bytes written and 9 guest flushes.

The runner ended naturally with status 3 after 253.097445 seconds at
`f3 c3`, RIP `0x7ff4fa0c14c2`, retirement 290,387,120. That is the next
unmodified userspace translation blocker, separate from the completed block
gate. The original source/input checks, UART, runner, post-exit checks and
full final disk are retained in `reference-block-pass-dd695d8.tgz`, 28906 bytes,
SHA256 `f18069041305e44d8f179747533b5da38b26dc8c034ba38aaa30ada60d380b41`.
Extracted metadata lives in `reference-block-pass-dd695d8/`.
