# Native libslirp SIGPIPE boundary

The unchanged Alpine06 network fixture reaches real DHCP and DNS through the
standard VirtIO-net driver and the native libslirp backend. After the prior
memory-NOT CPU stop is fixed, hosted run `reference-0661590-network-06` ends
with host exit status **-13 (SIGPIPE)** during APK's first HTTPS index request.
It has no final translator fault/state dump. The last progress line is
416,443,803 retired instructions, 89,901 calls and RIP `0x7ff979f1a5bb`;
that sampled RIP is not evidence of a faulting guest instruction.

The run lasts 418.174896 seconds. No HTTPS-success, repository-index or package
fetch pass marker is present. Guest kernel, Alpine binaries, CA bundle, package
keys and HTTPS verification remain unchanged.

## Exact input and source identity

| Item | Identity |
| --- | --- |
| Diagnostic kernel SHA-256 | `de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59` |
| Unchanged Alpine06 initramfs SHA-256 | `0ca2d2b3cacf835c2667a42e10982c7c47c0c91abd962294648e4513df60c169` |
| Network nonce | `052a81192a30cbed09a439a9ffb2c2a1` |
| Runtime source commit | `066159070224231a1cb5bf14e249c1dcbd7e7837` |
| Runtime source tree | `d3627f0765d067ac29cec7dad7c37cba5d377377` |
| Network runner | 301,376 bytes; SHA-256 `fccb0bc1fce29cd2d9496c58a49803959e554af31d81ac23815d21c8bb1b1018` |
| Native libslirp | 4.8.0; SHA-256 `12ee83fb069a5be30b9e450f69a5e07eec4861f2e9b574c46a4052f086c341f3` |
| Serial | 8,843 bytes; SHA-256 `2cef960098a24d2cc3514f9704c9068b2692fe425829908509be18557941f5e5` |
| Runner log | 6,433 bytes; SHA-256 `99b24202a7103d8ba1639a5821e8d528c338d44b8be0d7f1481da321cc4bcc02` |

The source contains the root-cause memory-NOT change from Skrillex
`3064ba3c292bec20dceec5d7f9ea90e1c4038067`. The archived build receipt records
the exact source, binary and passing system-MMU regression. The guest remains
a diagnostic Alpine fixture with the custom P1 kernel; this is not final stock
distribution acceptance.

## Host correction and meaningful negative test

Skrillex commit `76261bf5fa9e77d06c2331fbcda164aa18af7ae2` confines SIGPIPE
inside calls into the native Linux network backend. It temporarily blocks the
signal on the calling thread, drains a newly generated pending signal, and
restores the original mask. It preserves an already pending SIGPIPE and never
changes the process-wide signal disposition. The boundaries cover creation,
packet input, timers/poll and cleanup. An accepted packet is consumed once;
signal containment does not retry an already submitted frame.

The focused regression supplies a real closed local stream socket and invokes
`send(..., 0)` inside wrapped libslirp calls. The predecessor adapter dies with
SIGPIPE -13; the corrected adapter survives and verifies default, custom and
ignored dispositions, mask restoration and preservation of an earlier pending
signal. The original real ARP/DHCP, serialized-service and CLI gates also pass
in the local and exact-source VM builds. Raw tests and the source-contract
analysis are in Skrillex `docs/evidence/p1-net-sigpipe-20261218`.

This reproduces and fixes the embedding's signal-containment defect. There was
no host backtrace for network06, so the exact remote peer-close call is not
claimed. Concurrent unrelated SIGPIPE delivery can coalesce with a native
socket signal; this is not general signal virtualization. The ongoing actual
network07 replay has a separate directory and must establish its own outcome.

## Preserved packet

`network-host-sigpipe-evidence.tgz` contains the exact launcher, start/result
receipts, raw serial/runner and prior NOT-candidate build evidence. Its size is
12,708 bytes and SHA-256 is
`b4300c39e38d5ec1d098d2af61cffbf32a5927b66960543048dcc9306167e5e3`.
`host-sigpipe-stop/` is the byte-preserving regular-file extraction. No physical
device operation or guest workaround is part of this packet.
