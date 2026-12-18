# P1 dynamic userspace: software validation, 18 December 2026

The actual dynamic musl probe passes on Skrillex source
`e190f7f2cedbf06c43a895f79d34b0782e6572fd`, tree
`a41d2f7f965d1d812399661992ec1bc3cbbdec08`, using the unchanged S27 kernel.
The same image fails before main on the unchanged S27 runtime. Independent QEMU
TCG runs pass with both the S27 and the expanded P1 kernels. **This packet does
not claim physical Switch acceptance.**

| Run | Actual result | Completion |
|---|---|---|
| Native x86-64 child chroot | All five tests pass with exact packaged musl loader | Probe exit 0 |
| S27 Skrillex `19f53a8` reference | Page fault at RIP 0x416b39, stack write 0x7ffc908bbb38, error 7; stale guard remains after SYSRET | Runner exit 3, 101.200660 s |
| Fixed Skrillex `e190f7f` reference | Dynamic main, file I/O, mmap/protection, fork/exec/wait, two-thread TLS and actual futex wait/wake all pass; rescue prompt returns | Probe exit 0; identified auxiliary run stopped after completed suite, supervisor -15, 160.411634 s |
| QEMU TCG, S27 kernel | Same complete suite and rescue prompt | Original 60 s bound, timeout 124 |
| QEMU TCG, P1 kernel | Same complete suite and rescue prompt | Original 60 s bound, timeout 124 |

`hosted-validation.json` checks the complete ordered marker sequence against the
retained UART bytes; it records each raw serial and runner-log hash. CRLF is
normalized only for matching, with original files unchanged.

## Exact payloads

| Payload | Bytes | SHA256 |
|---|---:|---|
| Dynamic x86-64 probe | 17064 | e3ea380e8ec6cef54ca4eb43456fc3b53cbb72faf6e99f2d851ac7f0934b186a |
| Shared musl loader/libc | 842936 | b3cd9ba94264832655f7a9001dbedb016066b757049b4220f40d16103b64bc23 |
| P1 initramfs | 587187 | c508233d6ca2400c98e4a61b8cae39463b35d4a9a6b1ff3ae8e39ea99c517940 |
| S27 kernel | 1168384 | 5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7 |
| Expanded P1 kernel | 2413568 | de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59 |
| Fixed hosted reference binary | See run receipt | e9e751fbb68dd3538911935895e2fb7bff3d2f9d8a8c1818d5ba87c0a42b72ec |

The manifest retains the unchanged S27 rescue BusyBox and the real ELF64
PT_INTERP/DT_NEEDED identities. Probe/library/image/manifest hashes match two
fresh musl builds. The first recipe reached image creation but failed to locate
`chroot` because its PATH omitted `/usr/sbin`; its failure receipt and successful
explicit-path recovery remain in this packet. The corrected recipe completed
all steps in 32.345 seconds. This was an orchestration correction and did not
change target bytes.

The first attempt to start the fixed hosted run refused a mismatched Git HEAD:
the remote worktree then contained the exact verified patch atop `796464f`.
The CPU owner imported the exact committed `e190f7f` tree before the successful
run. The original assertion traceback is retained in `baseline-validation`.
The accepted fixed run verifies clean HEAD, exact tree and executable hash.

`build-evidence.tgz` preserves all build logs, ELF inspection, compiled probe and
image. `baseline-validation.tgz` and `fixed-validation.tgz` preserve complete
launchers, start/final receipts, UART and diagnostics. The expanded kernel build
provenance is maintained by the root integration work; this packet binds its
actual input hash. Software testing is distinct from the root operator's later
physical capture and does not replace it.
