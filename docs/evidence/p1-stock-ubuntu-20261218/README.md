# Original Ubuntu kernel: inputs and first cold-boot gate

P1 acceptance requires an unchanged distribution kernel and stock packages.
The earlier small P1 kernel remains a diagnostic aid only. This packet starts
the independent original-kernel lane using the existing project pin for Ubuntu
24.04 LTS `6.8.0-151.151`; it does not rebuild or patch the guest kernel.

## Original inputs

The kernel package was reacquired from the official Ubuntu archive and matches
`Skrillex/docs/linux-replay-inputs.sha256`:

| Input | Bytes | SHA256 |
|---|---:|---|
| `linux-image-6.8.0-151-generic_6.8.0-151.151_amd64.deb` | 14889294 | `0100b9df02a44fd4038bf4f0b98e3f8699bfb6c398d8eeac3c607af34f96a2f8` |
| `vmlinuz-6.8.0-151-generic` | 15128968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| `linux-modules-6.8.0-151-generic_6.8.0-151.151_amd64.deb` | 39393472 | `b1784b7a049c8b1841bcb464bb2b8d101a0c265bf2263059d815bef1f4aed91a` |
| `config-6.8.0-151-generic` | 287674 | `2a95703373dff24b38861577b0cd79869e2fd7470ed532dca4ec34b37a7701b4` |

The companion module package was checked against its exact entry in the
official `noble-updates` package index; the index SHA256 and length match the
retrieved InRelease metadata. Downloads use HTTPS. No GPG verification is
claimed: this host has no gpgv/Ubuntu archive keyring pair. Both packages were
extracted with `dpkg-deb -x` into an isolated directory, never installed on the
host. Original packages and the full index remain on the VM at
`/srv/mirbi/memory/projects/p1-a6a743/stock-ubuntu-6.8.0-151/`.

The unmodified config enables `VIRTIO_MMIO`, `VIRTIO_MMIO_CMDLINE_DEVICES`,
`VIRTIO_BLK`, `VIRTIO_NET`, `EXT4_FS`, `DEVTMPFS` and `DEVTMPFS_MOUNT` built-in.
Standard MMIO discovery therefore has no kernel-config blocker. VirtIO-GPU and
VirtIO-input are stock modules. The GPU module depends on `virtio_dma_buf`;
input has no additional module dependency. Exact original module hashes,
vermagic and modinfo output are in `stock-input-qemu/`.

## Independent QEMU control

Ordinary QEMU TCG boots the original Ubuntu kernel with the unchanged Alpine03
diagnostic initrd. It reaches release/uname, both APK commands, local-userspace
PASS and the original dynamic BusyBox shell prompt. The 90-second bounded
control ends at timeout status 124 after 90.078 seconds, with all expected
markers already present. No network interface or disk was attached.

This verifies the stock kernel and diagnostic initrd can boot together under a
conventional machine model. It is not Skrillex execution, physical execution,
a matching Ubuntu userspace, systemd/KDE acceptance or GPU acceleration.
The exact command, library path, input hashes and raw logs are preserved.

## First Skrillex cold run: duration insufficient

Exact runtime `80f7f74a66e60e5d82e129195f9e188bc940597c`, binary SHA256
`0e85e3572d6e9a32cec674ac9a808ef9845314f648d84df826668bf34479e458`,
starts the original kernel from its normal compressed entry. It is bounded to
600 wall seconds, 3.2 billion retirements, 440000 calls, 1536 MiB guest RAM,
4 GiB address-space limit and nice +10. No warm checkpoint is used.

The run ends solely at the wall-time limit: status 124 after 600.199183 seconds.
Its last periodic progress record is 388573176 retirements, 49311 calls,
RIP `0x05000ddf`. UART contains only the KASLR-disabled message. No unsupported
instruction or platform fault was observed, and no kernel/userspace acceptance
marker was reached. A final exact retirement count is unavailable because the
timeout terminates the runner; this is incomplete evidence, not a boot failure
or success. The process is gone and was not restarted with the same bound.

The 45-byte UART has SHA256
`cfa9cadb286d9685f2b9112e22ece9ac3c275a99ff994b01e3cb1e30875b6e39`.
The 5833-byte runner log has SHA256
`0031e02b2f2e87a97b07bced104f2463112b6c64aa337d5506bc8913c507a957`.

## Reproduction packets and next gate

`stock-input-qemu-evidence.tgz` is 130105 bytes, SHA256
`f9ec787929385f661cbde12d5deb500da1fa38d5f764ca841c1a3d9ec99d4c35`.
It includes original package/config receipts, fetch recipes, InRelease, module
metadata and QEMU control logs. Its extracted copy is `stock-input-qemu/`.

`stock-cold-600s-bound.tgz` is 5258 bytes, SHA256
`e5705996fc15966ecb2594a3a652f1e0d1d6c6150253f9795833f772b5bc57ae`.
It includes the original cold launcher and every raw/result file.

A separate extended cold run is launched on the now-qualified MOVAPS runtime
`12c7a275390532962ce67cfb9d9f23323a147872`, with a 5400-second wall bound and
unchanged 3.2-billion-retirement/call/memory limits. This duration is justified
by the measured roughly 0.65 million retirements per second and the earlier
project stock-kernel cold path of roughly 3.1 billion retirements. Both the
longer bound and changed runtime are explicit; it is not a continuation or a
claimed result of the first process. Its separate receipt is pending.

Matching official Ubuntu Base userspace and stock package installation are the
next target. The mixed Ubuntu-kernel/Alpine diagnostic fixture does not replace
that full-distribution gate.
