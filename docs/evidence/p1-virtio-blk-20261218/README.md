# P1 VirtIO-blk: first real guest filesystem read

**The standard Linux virtio-blk driver discovers the virtual disk and successfully
mounts and reads ext4 through Skrillex's existing VirtIO MMIO backend.** The full
write/sync/remount check remains incomplete because a subsequent dynamic `umount`
hits an unsupported SHUFPS instruction. These are hosted software results; no
physical Switch operation was performed by this test.

## Observed chain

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
