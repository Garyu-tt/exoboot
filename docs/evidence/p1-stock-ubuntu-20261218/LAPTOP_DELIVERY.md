# Verified delivery of the stock desktop inputs to the laptop

The original stock-package Ubuntu desktop image qualified by the separate
QEMU control is now materialized in a new directory on the owner's laptop:

```text
C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-stock-ubuntu-desktop-a6a743-v1
```

This is input preparation and transport evidence. It does not establish a
physical guest boot, desktop or accelerated rendering. No COM3, SD, slot,
wireless-profile or physical-host operation was performed for this delivery.

| Delivered file | Bytes | SHA-256 |
| --- | ---: | --- |
| `ubuntu-desktop.ext4` | 3,221,225,472 | `32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202` |
| `ubuntu-desktop.ext4.gz` | 735,428,534 | `17af37c646cbf2f26e4d00d2c62627544e97539cd3aba024cde6a6e51f9918c4` |
| `vmlinuz-6.8.0-151-generic` | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| `initrd.img-6.8.0-151-generic` | 19,657,493 | `6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863` |

The original VM image remains at
`/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-session-disk-01/ubuntu-desktop.ext4`.
The new preparation and transfer directory is
`/srv/mirbi/memory/projects/p1-a6a743/stock-desktop-delivery-01`.
Large image/kernel/initramfs payloads are not committed here; their exact
locations, sizes and digests are preserved.

## Actual checks

Streaming gzip level 1 with an empty filename and mtime 0 computed the full
original ext4 SHA during the same input pass. Open-descriptor and pathname
identities matched before and after: device, inode, mode, size, mtime and
ctime. A final identity check after delivery passed for the original image,
kernel and generated initramfs. Source contents and permissions were retained.

The existing pinned SSH/SFTP connection transferred 770,228,226 bytes from VM
to a newly created Windows Documents directory. Strict host-key checking stayed
enabled and host-key updates disabled. The batch created its directory without
an overwrite fallback and transferred only `.partial` destinations. No public
service or new network configuration was introduced.

The laptop checked every transmitted size/SHA, expanded the verified archive
with an exact 3,221,225,472-byte upper bound, checked the decompressed stream,
and reread the actual written file to verify its SHA. Each final rename was
atomic and refused an existing destination. No `.partial` files remained.
Preparation took 67.65 seconds, SFTP 46.75 seconds and the final receiver
57.27 seconds; their finite supervisors completed with exit zero.

## Preserved first failure and correction

The first receiver stopped before decompression. On the installed Windows
Python 3.14.5, the observed pathname `stat().st_ctime_ns` represented creation
time while `fstat().st_ctime_ns` represented change time. The descriptor and
pathname agreed on volume/file ID, mode, size, mtime and explicit birthtime.

A separate versioned verifier used those stable fields on Windows, retaining
all hash checks. It consumed the same sealed manifest and payloads. The first
source, failed stdout/stderr and result remain; no input was regenerated to
make verification pass. The final verifier SHA is
`8dde73a4a46d4facf991cbfdb706b0ecebcb2e6d1f6374e8f8358e36cac63671`.
Its final receipt on the laptop is `receiver-v2-result.json`, SHA
`f48ba60f9ce4f0d7cac42711dc200292aa44c27df528fdc458e467ee78ee6383`.

## Reproduction and handoff

[laptop-delivery](laptop-delivery/) preserves the full small packet, scripts,
instructions, first failure, successful continuation and byte-exact raw logs.
The immutable 24,872-byte `stock-desktop-delivery-evidence.tgz` has SHA-256
`61090f83e2c2d54d88a2da98060c0c8e51d5dc6ef94cec5cd9fd0c9d9889a9d2`.

Use `handoff.json`, the original `windows/delivery-receipt.json`,
`windows/receiver-v2-result.json` and its supervisor receipt for the outcome.
Use `vm/source-identity-final-exact.json` for exact large integer identities;
`vm/snapshot.json` is only an early convenience summary that passed through
JavaScript number conversion. The byte-exact source and receiver receipts did
not pass through that conversion. YodaBR handoff record 1340 indexes the result.

The scripts are once-only recipes with exclusive output creation; they are
not an instruction to rerun an already completed transfer. Keep the delivered
ext4 pristine. A future writable guest boot needs an independently identified
copy and a separately approved physical storage/boot procedure.

Original Windows CRLF is retained in raw stdout and launch receipts. The
staged Git blobs are compared byte for byte with the exported packet; the
whitespace check treats CR at line end as data rather than normalizing it.
