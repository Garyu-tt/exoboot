# G03 ended during LLVM initialization

On 2026-12-20 at 00:35:12 UTC Native11 returned raw status 3 on the
same physical Switch Lite. PID 24731, start tick 16894479, began at
2026-12-19T21:35:29Z. After [the first completed Xorg status](G03-XORG-0026.md),
0035 checked identity and 0036 requested a second read-only status at
00:33:52. No complete second block or ready display was observed. There
was no client delivery and no capture request. G03 must stay closed.

## Terminal records

```text
stop=unsupported guest instruction rip=00007017dc2bf65b retired=6075648321 opcode=66 memory=00007ffccecbf820 port=0000 calls=755382
guest-code-fingerprint version=1 rip=00007017dc2bf65b window=15 length=15 complete=1 sha256=ad86eedd32bd54b20b2e5436c94322f19cc332bc00638705c9e2f7ab2895b362
native-presenter capture=failed stage=closed_without_resource code=125
native-presenter close frames=2451 success=1 resource_frames=2448 cursor_frames=0 clear_frames=3
virtio-blk read=79623168 written=0 guest-flushes=0
```

The 2451st frame was a reset clear. Producer and consumer both reached
2451. VirGL closed cleanly with six contexts created and six destroyed,
4906 fences and 4909 commands, zero rejected commands and zero backend
failures. The capture facility closed unarmed. No X window, orientation,
guest renderer, guest 3D or desktop result follows from these counters.

The 360 samples recorded a maximum VmHWM of 273944 KiB and minimum
MemFree minus CmaFree of 1789052 KiB. The runner's interval was
10781554584742 ns, 6075648321 retired instructions and 755382 completed
calls with no accounting fault or counter overflow. This averages
563522 guest instructions/s across the mixed workload. Of 2702279332
fixed-cache lookups, 1086652389 missed (40.21%). Of those misses,
1076872057 were PC mismatches (99.10%). The runtime emitted 1086622803
blocks successfully, about 100785/s. This measurement includes boot,
diagnostics and Xorg startup. Use matched segments for comparisons.

## Private evidence inventory

The final observer downloaded separate files at 00:36:16–17 UTC.
Command 0037 verified the unchanged boot, absence of the runner,
supervisor and memory observer, and matching physical hashes of the
three large files. The snapshot was sequential. No raw X11 records
or credentials are included here.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| serial.log | 75168 | fef469b304c08a2718d3654af7549b51835b92f0257497f70bb75e05ca452ce5 |
| runner.log | 5848316 | 7531a52643ed9bfae71f396087f4627bdf5063a4544fa7f61cb2fc3f709d499f |
| memory-samples.tsv | 19501 | 19ed9a561a25d471551bcec3534507d767edea6e8ee75874dfad992c038aa927 |
| raw-status | 2 | 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 |
| end.utc | 21 | c319806b21f6ca3e84648fcb098e7999e4f7b9c5308bab940d32d07310b674da |
| completion.json | 119 | 054c9f4067f11c6de6d97f4e89738a71739d9538b5f2bcd5df5bd67c05b4eaa0 |

## Isolated hardware regression

The [Skrillex reproduction and fix](https://github.com/Garyu-tt/skrillex/tree/a715fc30e4deaa4f6a92778abbc7f71bf383d35e/docs/evidence/p1-native12-llvm-call-20261220)
identify the single matching guest ELF location in libLLVM.so.20.1 at
offset 0x48bf65b. The padded REX.W near call targets __tls_get_addr@plt.
The Intel AMD64 oracle and before/after reproduction are preserved there.

0038 staged the standalone 984832-byte ARM64 stack regression in new
RAM storage. SHA-256
`942429fc4af098094dcca140d02934e402b23c1428d3475ea210be78a708256b`.
0039 ran its --tls-call selection once on the same Switch boot at
00:48:00 UTC. Physical output follows.

```text
AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (USIR)
AMD64 TLS CALL rel32, 64-bit return, prefix bounds and precise restart: PASS (AArch64)
N12_PHYSICAL_STACK=0
```

The two test lines have stdout SHA-256
`5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b`.
Stderr was empty. The standalone control covers the corrected instruction.
Native12 packaging, full-profile controls and a new physical session each
need independent evidence.
