# Completed VirtIO GPU submissions in an installed1280 build

A local ARM64 package built with the optional counters passed all 161
command checks on 20 December 2026 UTC. This was an offline qualification.
G06 on the physical Switch still uses the original Native14 binary with
submission counters disabled. No physical deployment, guest rendering or
desktop session is claimed here.

## Selection

The integrated runtime builder accepts the following group of options
with its existing pinned source, bundle, archive and output arguments.

```sh
--cpu-profile experimental-amd64-v1 --native-cache dense-two-way \
  --fixed-cache-diagnostics --with-installed1280 --with-gpu-submits
```

All five switches must be spelled out exactly once for this combination.
Select `--package` to produce the archive. Keep builder assertions
enabled. At runtime the installed profile still needs `--installed1280`.
An active VirGL GPU and `--runtime-stats` are needed for the submission rows.

The audit checks the main compile command, both adapters that include
the conditional API, transitive headers, the ELF function and row format,
the independent controls and the package or qualification receipt.
The default build has no extra feature flag in the manifest. The new
standalone auditor reproduced the original Native14 audit with only
`--with-installed1280`. Adding the submit selector to a build without
the evidence must fail.

## Results

The tested source was Skrillex `5cb0883777e67d136f34a49ddf9641c0df5a9669`
with the same Exoboot native source export as Native14, commit
`88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3`. The two builder tools here
are identified separately. The build ran from 05:12:08 to 05:24:46 UTC.

* All 156 inherited command outcomes and five new zero-status checks
  matched. There were 46 expected nonzero results. The new checks compile
  the two GPU regression variants, run both on QEMU Cortex-A57 and read
  the integrated ELF symbol table.
* A separate local review rehashed 322 command streams, matched all eight
  runtime library entries to Native14, checked the 31 archive members and
  reproduced the cache and submit audit. Another 25 runtime argument tests
  passed on this exact binary. The local argument checker had to resolve
  the host library root independently of its new output directory.
* Of the 15 adapter objects, 13 matched the original build byte for byte.
  The two demo objects that embed the source directory in diagnostic strings
  differed. Recompiling just those two with GCC's macro prefix mapping,
  using the new build directory for the embedded strings, reproduced both
  object hashes and every byte of the final linked executable. The existing
  display demo sources still emit unused-parameter warnings.
* With no GPU requested, QEMU AArch64 reached the 262,144 instruction
  limit on the original Ubuntu kernel with G02, installed1280 and the
  compressed disk read-only. RIP `ffffffff82270ae6`, 32 calls, 237,187
  native blocks and 236,916 cache hits matched Native14. Standard output
  matched exactly. Only the elapsed time in standard error differed. This
  control covers the start of the boot path with no GPU telemetry expected.
* Separate AMD64 and QEMU AArch64 device tests with a renderer double
  produced identical outputs for each configuration. The enabled version
  checks counts, byte totals, resets, isolation and failure exclusion.

| Artifact | SHA-256 |
| --- | --- |
| Builder | `930533582f742df3cfcded36c3fd01389bab4b8b2199c23a98787affcb4c3cf3` |
| Auditor | `ce17cab76b5d5dc62a4716747fedab06ceb652d5b9ed521b988ac736b6bde316` |
| 668,536-byte ARM64 program | `e1a3e35e0fb2b5022ed3e56c048a6592ae02cec7a3a933ec1f2bd1e20ad513d3` |
| Manifest | `6a7e0ee84ef12b4583b1c7f0a0371267e1e929ef3f8a735550d3c7ba7df03809` |
| 7,830,935-byte archive | `e9f7eacc03e42e9dee8d35a97f211b3be02e7d4d17aafb86a6ebfbf3c0b33b3f` |
| Commands | `fe6c48eb615d594c42160aac6cdc579461532a32ea904ce878ef7d6bae4208de` |
| Diagnostics audit | `3d41ce784b2c6628b43712bc32e2bc0a5573981ca9b341710b161a17237dabe2` |
| Disabled regression stdout | `537ef667c3c2b675b9d41f5be843eef47816653b6ff088ef6723cfe9948bc6bc` |
| Enabled regression stdout | `bfbffde363c2b7c35d11eb6bed930846c5f164818176f595560dc06ffb1a5b57` |

## Rechecking

Run the following from the Exoboot root with the archived package output
and the exact source checkout. The three suites passed 32 tests in total.
All seven new tests also passed with optimized Python.

```sh
(cd tests && python3 -B -m unittest fixed_cache_diagnostic_builder_gates \
  installed1280_builder_gates gpu_submit_builder_gates)
python3 -IB tools/p1/fixed_cache_diagnostics.py --output-dir "$OUTPUT" \
  --source "$SOURCE" --commit "$COMMIT" --tree "$TREE" \
  --with-installed1280 --with-gpu-submits
```

A successful submission can contain zero command words. The nonempty
field counts successful submissions with data. Neither identifies a
client or draw. A future [host interval](../p1-guest-3d-interval-20261220/README.md)
must be joined to [client queue events](../p1-glx-control-queue-20261220/README.md)
and an independently verified [desktop session](../p1-plasma-session-20261220/README.md).
The physical display needs its own observation.
