# Physical S29: original Alpine userspace and standard VirtIO block

**PASS, 18 December 2026.** The physical Switch Lite executed the original
Alpine 3.25.1 x86_64 userspace under Skrillex, completed the standard VirtIO-blk
read/write/remount challenge, ran its original `apk` executable and package
database, and answered one fresh interactive command through its original
dynamic BusyBox shell. This sample uses the existing diagnostic guest kernel;
it does **not** qualify the original distribution kernel or complete P1.

## Exact inputs

| Input | SHA-256 |
| --- | --- |
| Native ARM64 runner, 927,072 bytes; CPU source `12c7a275390532962ce67cfb9d9f23323a147872` | `ded18134789a6906cbdbab64718d4b67a54c2307e63c9142b8b340c168930197` |
| Diagnostic kernel `6.12.117-skrillex-p1`, 2,413,568 bytes | `de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59` |
| Original-preserving Alpine image 05, 3,834,349 bytes | `52e334f772f384a4e24788145b75d37636f248da0d7cc761cbaec48f999c84bd` |
| Original 16 MiB ext4 fixture | `aa09d16805e6f39f58965c0af3e2cb3020889d4eb0e27cbc72c20ae1fd30d44c` |

The CPU source and tests are preserved in [Skrillex draft #1686](https://github.com/Garyu-tt/skrillex/pull/1686),
stacked on the preceding SYSRET fix. Image construction, unchanged-distribution
member checks and the earlier software block control are in the adjacent
Alpine and userspace packets. No guest libc, APK, BusyBox or Linux source was
patched for this sample.

## Observed acceptance

The standard `virtio_blk` driver discovered the 16 MiB `vda`. The guest read
fixture nonce `257a604bd141a8620188ca8c9b4e96f5` and value `197`, mounted the disk
read/write, wrote and synced `610\n`, unmounted it, mounted it read-only and
verified the result. The result file SHA-256 is
`f914a3811284ffbf907a3ecc99897e430c8f401b200c67643561f3cff73e50ea`.
`P1:ALPINE block-exit=0` follows the complete challenge.

Original `apk-tools 3.0.12-r0` reported its x86_64 build and successfully read
the database of 16 installed packages. Warnings about absent cached remote
indexes are retained; this is an offline package-database check, not a network
or package-installation acceptance claim.

After observing `skrillex-alpine# `, the operator delivered exactly one command
with fresh nonce `986cc4d775463064250096d6c9b683a3`. The later UART contains the
complete response in order: BEGIN, `x86_64`, `6.12.117-skrillex-p1`,
`P1-ARITH:346`, END and a new shell prompt. The command echo cannot satisfy
these markers. The delivery helper pins the observed 8,368-byte prompt prefix
and the 8,396-byte prewrite UART, runtime hash, PID 2772/start time 2245403,
FIFO and stdout inode, and host boot ID
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. Later append-only kernel entropy output
was allowed without retrying or weakening identity checks.

The runner was deliberately stopped with SIGTERM **after** that response.
Raw status `143` records this operator stop; it is neither a normal guest
shutdown nor an unexplained failure. Host uptime 22454.03 to 23096.75 gives
642.72 seconds for the entire bounded session, including operator observation
and input. It is not an exact boot-time or performance benchmark.

## Preserved evidence and independent review

`sample-29-final.tgz`: 66,480 bytes, SHA-256
`c5e6e946768706fc7814ac60273e251bc87a5ff03f171dc3efc5ec2bbe3885c5`.
It contains raw UART/runner logs, before/after host mounts and memory, input and
output hashes, delivery prefix snapshots, exact command, stop intent and final
disk. `result.json` is the existing-console export receipt; no second serial
port was opened. The FIFO is archived as metadata and must not be extracted
as a live endpoint when reviewing the packet.

`userspace-independent-review.json` independently verifies archive identity,
marker order, package count, nonce response and delivery prefixes. It also
records extraction of only the regular disk member for read-only `debugfs`
readback and `e2fsck -f -n`, which returned zero. The final disk SHA-256 is
`542942e2cc9bc29dca814f71f75bb2ef5cafa05c0f1a4438158d401bedd97def`, identical
to the earlier hosted result. The original fixture remains unchanged.

## Reproduction and scope

The adjacent `launch29.sh` is the exact single-use RAM-host launcher, with
input hashes, 1536 MiB guest memory, instruction/call limits and a 900-second
wall bound. `p1_prepare_s29_a6a743_v1.py` preserves the laptop preparation
recipe. The acceptance helper's optional `P0_ACCEPT_PROMPT` selects the
original Alpine prompt; its previous default and one-attempt identity
contract are unchanged. A new attempt requires a new sample directory and a
new nonce after actually observing its prompt.

S27, the A slot and SD configuration were untouched. Before/after S29 mounts
show only the RAM host filesystems. A full distribution kernel, systemd,
network package downloads, guest graphics/input, KDE and optical video remain
separate gates. See the mandatory architecture contract: diagnostics are not
required guest modifications for the intended product.
