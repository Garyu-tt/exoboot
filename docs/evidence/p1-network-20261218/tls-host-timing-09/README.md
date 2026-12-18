# Network09: native TCP closes before the guest ClientHello

The unchanged Alpine network fixture again passed DHCP and DNS, then failed both
verified APK HTTPS index requests. No new unsupported instruction or guest fault
was reported. The captured native socket trace establishes the event order:
**both sockets returned receive EOF before their first positive-length send
attempt containing a TLS ClientHello prefix**. Frequent native polling continued
through each interval. A remote idle deadline is consistent with this evidence;
the remote server's configured policy was not independently inspected.

This is a hosted reference-engine diagnostic run, using the existing diagnostic
kernel. It is not a physical, stock-kernel, KDE, GPU, or complete network pass.
No guest binary, TLS verification, payload, clock, timeout, CPU source, or cache
policy was changed. The single added observation was the original private Ubuntu
`strace`; a separate read-only observer subsequently timestamped log visibility.

## Exact execution and raw packet

| Item | Identity |
| --- | --- |
| Source | `f622be1e1c89537b8a08f1fcc94c8267614a3a28` |
| Source tree | `a9e34ad3a587793ce4225610f36fb2ee45f51f6b` |
| Hosted runner SHA256 | `dda94bd12c6ffd93f703b9ae2439dcbaca5ccd75691d7879bea7036abbbc4abf` |
| Diagnostic kernel SHA256 | `de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59` |
| Unchanged Alpine image SHA256 | `0ca2d2b3cacf835c2667a42e10982c7c47c0c91abd962294648e4513df60c169` |
| Start | `2026-12-18T07:47:15Z` |
| Elapsed | `579.273109` seconds |
| Raw exit | `-15`, deliberate owned-process stop after failed probe and prompt |
| Last periodic count | `480492465` retired / `98520` calls; not a final retirement total |
| Guest outcome | `P1:ALPINE network-exit=1`, then `skrillex-alpine#` |

`network09-native-tls-evidence.tgz` is **3,918,295 bytes**, SHA256
`e708301f5916f52f64d48e7b9f2a369b8284db0eb3b8be93a1eeb208be55a057`.
It contains 53 manifest-listed files plus its manifest: complete raw native trace,
UART, runner log, launch and observer scripts, identity receipts, analysis inputs
and outputs, original `strace` package and signed-index verification material.
All 53 listed hashes were verified after byte-exact transfer and extraction.

The native trace is 15,560,934 bytes, SHA256
`4f9ab8e0ef9399e2b510501d25849b3144d7ddd4559f91d37a2388f0094f6a9f`.
The UART is 9,389 bytes, SHA256
`5584a4bad9fe5fe2cbc5fc03490b9e7aa006b50cb284c44ee9dc5b6701ae1aa7`.
The complete manifest is also exposed beside this README. Large raw and package
files are retained inside the archive; selected reports are exposed for review.

## Native timeline

Both connections targeted `151.101.194.132:443`. Values below are differences of
the exact `strace -ttt` epoch timestamps, calculated with integer microseconds.
These are host wall timestamps, not guest TSC or assumed monotonic timestamps.

| Observation | TCP1, fd 3 | TCP2, fd 4 |
| --- | ---: | ---: |
| Connect UTC | `07:53:35.748699` | `07:55:29.994072` |
| Connect → receive EOF | 61.041878 s | 61.021877 s |
| Connect → first ClientHello send attempt | 108.665716 s | 69.837021 s |
| EOF → first ClientHello send attempt | 47.623838 s | 8.815144 s |
| Native fd polls before EOF | 5,726 | 6,041 |
| Maximum consecutive poll-entry gap before EOF | 35.518 ms | 124.865 ms |
| Maximum observed poll syscall duration | 0.470 ms | 1.193 ms |
| Positive-length receive before close | none | none |

The first payload in both cases begins `16 03 01 06 0b 01 00 06 07 03 03`, a TLS
record/ClientHello prefix. TCP1's first 1,460-byte send returned success after EOF;
its next 92-byte send returned `EPIPE`. TCP2's first 1,460-byte and next 92-byte
sends returned success after EOF; a subsequent 7-byte TLS alert send returned
`EPIPE`. A successful local send after receive EOF does not establish delivery to
the peer. No server TLS payload or certificate was received in either trace.

`analysis/timeline.json` preserves selected raw syscall lines, original line
numbers, exact timestamps, and maximum-gap endpoints. Its analyzer parsed all
relevant trace lines without exceptions. The polling evidence excludes a missing
60-second host service interval; it does not measure every callback cost or prove
there were no unrecorded guest queue drops.

## Guest progress during the delay

The observer started after TCP1 connect. Its historical prefix already contained
`random: crng init done`, visible by TCP1 **+41.322042 seconds**. This is an upper
bound, not the exact initialization time. Historical prefix RIPs must not be
assigned that timestamp. Later append records were observed at a 100 ms polling
cadence; concatenating all recorded chunks reconstructs both logs byte for byte.
The observer's wall-minus-monotonic offset range was 25,551 ns over its lifetime.

The following TCP2 locations are **inferences from original ELF instruction
boundaries**, except the explicitly marked kernel location. Guest ASLR maps and
instruction bytes were not captured. The inferred libcrypto base
`0x7f3241116000` matches all 16 distinct low-cluster RIPs at instruction starts in
the original ELF; the next-best candidate covers 8. The inferred musl base
`0x7f3241719000` matches all 6 high-cluster points. Each complete selected cluster
has one qualifying page-aligned base within its assigned ELF, and their mapped
load spans do not overlap. This is strong structural consistency, not a captured
mapping. Full alternatives and original ELF hashes are retained in the archive.

| TCP2 time, observed visibility | Retired | Original ELF location under that inference |
| ---: | ---: | --- |
| +3.645736 s | 424441802 | libcrypto `0x296441`, unnamed internal text |
| +9.478686 s | 428446992 | libcrypto `0x926e2`, unnamed internal text |
| +14.806418 s | 432451536 | **kernel `mas_wr_end_piv+0x1a`**, sized symbol, direct `nokaslr` mapping |
| +20.033627 s | 436458104 | libcrypto `0x7ed91`, unnamed internal text |
| +25.458995 s | 440463981 | `BN_copy+0x6` |
| +30.684233 s | 444465976 | `CRYPTO_clear_realloc+0x9d` |
| +35.909167 s | 448473222 | libcrypto `0x99985`, unnamed internal text |
| +41.436354 s | 452475437 | `CRYPTO_clear_realloc+0x9d` |
| +47.164091 s | 456477562 | musl `memchr+0x22` |
| +52.792838 s | 460480177 | musl `0x2b02a`, unnamed internal text |
| +58.522628 s | 464481250 | musl `0x3b1cd`, unnamed internal text |
| +64.250740 s | 468481681 | `BUF_MEM_grow_clean+0xf1` |

TCP1's twelve timed samples are all user-range addresses. Under the same inferred
mapping, two are inside the actual sized `EVP_DecodeUpdate` symbol and one is in
`CRYPTO_zalloc`. Earlier retained kernel samples include `chacha_permute`,
`blake2s_compress`, and scheduler functions, but their exact placement relative to
TCP1 connect is unavailable because they were in the historical observer prefix.

These samples are compatible with decoding and allocating certificate/material
buffers before ClientHello. They do **not** establish a CA-file parsing call
stack, prove the exact role of each unnamed function, or measure time shares.
There are 11 user-range and one kernel point during TCP2; none of those twelve
points is an entropy-function sample. Sparse instruction-count sampling cannot
exclude unsampled work. CRNG already being ready before TCP2 means a seed-only
change has not yet been shown sufficient to remove this second delay.

## Reproduction and limits

Extract the archive into a new directory, verify every `MANIFEST.json` entry, then
run `analysis/analyze-network09.py <extracted>/network09-native-tls-evidence/run`.
It validates original result hashes, parses both native connections, checks EOF
ordering and poll gaps, and reconstructs raw logs from observer records. An
optional `--output` path must be new; the script refuses to overwrite it.

`map-rip-candidates.py` and `attribute-progress.py` encode the retained remote
analysis/rootfs/tool paths and original ELF identities. They only read original
ELFs and create derived reports; they do not execute guest code. Dynamic function
names are reported only when a nonzero-size symbol contains the sampled offset.
Nearby names printed by objdump are not accepted as enclosing function names.

The original Ubuntu `strace 6.8-0ubuntu2` was extracted privately, not installed.
Its package hash was checked against the full Noble main Packages index, whose
hash was verified against the valid signed InRelease using the original archive
keyring. The package, index, signature outputs, loader control and actual owned
socket-child control are retained. No service or system package was changed.

Tracing adds overhead. The earlier untraced network08 also failed, but these two
runs are not a controlled speed comparison. No new guest command was supplied.
No CPU, TCP, TLS, guest-time or cache-policy change follows merely from this
packet; a future causal candidate must retain these failure observations.

The separately qualified MOVDQA CPU correction and ARM64 evidence are already
published in draft Skrillex PR #1692 at remote head
`340d1f7ec2fe0cf7e90ad68a32babde400d459b8`. That CPU-only publication tree is not
relabeled as the network-integrated f622 execution tree.
