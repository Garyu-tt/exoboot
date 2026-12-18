# Physical native RDSSP runtime preflight

This packet preserves a **28,541-byte immutable prefix** of the still-running
serial11 capture, exported at 15:45:53.504 UTC on 18 December 2026. SHA256:
`8f05e62beb2b43b9311c7d43b3866b14dc0f6e1b818c2b85322f0796406ae068`.
Its first 15,927 bytes exactly match the earlier
[staging snapshot](../staging-01/). The saved command receipts cover the next
five sent-once commands, 0013 through 0017. This export only read laptop files;
the coordinator alone performed the physical actions.

## Runtime delivery and dependency verification

The 4,423,652-byte addon came from the separate full native v3 build of
Skrillex `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree
`a3a37993b2203f63f440b75341591e6fed73adf5`. Its archive SHA256 is
`c920d716bbc41fbc16ab30a0f3e76a622e5919f0458fe07ab533475d504b70ae`.
The device checked the received archive and the complete extracted checksum
list; delivery and unpack returned raw 0. The observed runtime pins are:

| File | SHA256 |
| --- | --- |
| `bin/linux_direct16` | `1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9` |
| `MANIFEST.json` | `e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb` |
| `SHA256SUMS` | `2b12886c17a0ae35f8c4a2a2c5d2d78969b4f313deaaed72d7b6fd4d55a40344` |

All 23 entries in the new checksum list have target `OK` output. The original
S30 dependency-list digest remains
`177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539`;
all 71 existing entries print `OK`. The native loader digest also matches its
original pin. Host boot remains
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` and the stored completed S30 status is 143.

The saved sender plan, readiness, launch and transfer files identify port
26322 and nonce `e66a019d9be537e0205ab6fe8ebbf4f9`. The sender's expected
digest is corroborated by the actual receiver check; sender bytes alone would
not establish integrity. The separate
[full build packet](../../p1-integrated-native-runtime-rdssp-proshka-20261218/)
contains the component qualification, including all 69 command records.

## Actual short native execution

The test ran from device UTC 15:41:58 to 15:41:59 with the packaged synthetic
preflight kernel/initrd, 64 MiB RAM and a 200-instruction limit under a 30-second
outer deadline. It returned raw **3** at the expected guest HLT, with **8
retired instructions and 1 call**. It did not boot the stock Ubuntu guest.

NVIDIA contexts opened successfully on Tegra X1 rev B. The log identifies
OpenGL `4.6.0 NVIDIA 32.3.1`; three contexts were created and destroyed, with
zero backend failures. Host RNG setup used 32 getrandom bytes with sensitive
diagnostics omitted; the log explicitly leaves guest consumption unverified.

The presenter reported one frame, producer 1 and consumer 1, **resource 0**,
and successful closure. Guest GPU commands, fences and guest-copy counters
are all zero. This is the presenter's cleanup blank frame. It establishes
native context/presenter compatibility for this small test, with no guest
rendering, visible desktop or KDE acceptance.

The captured stdout is **129 bytes**: 127 bytes of host nvgldemo diagnostics
followed by guest bytes `63 49` (`cI`). It is not an exact two-byte stdout
result. [stdout-from-serial-hex.bin](stdout-from-serial-hex.bin) reconstructs
those bytes from the device's `od` output. The separate
[runner-from-serial-cat.log](runner-from-serial-cat.log) reconstructs the
3,240-byte log by normalizing the serial terminal's CR translation. Both
lengths match the device's `wc -c` output; they are derived from the primary
serial prefix, not independently device-hashed log exports.

## Memory and next gate

The post-preflight sample is MemFree 2,776,584 KiB, CmaFree 515,072 KiB and
SwapTotal 0. It is an observation, not the final launch admission. The launcher
must repeat the fresh poststage gate before its new COW allocation, retaining
the full CMA and host reserves and crediting the already resident base only
once. The stock S31 guest has not launched within this snapshot.

[verify_saved_evidence.py](verify_saved_evidence.py) checks all 16 exported
artifact sizes/digests, five sent-once command identities, unchanged earlier
prefix, exact runtime pins, all new checksum lines and the actual short-run
metrics. Its read-only result is [verification.json](verification.json).
