# Profile 14 cache/MMU diagnostic v3

`EXO_R228_PROFILE14_CACHE_MMU=1` selects an isolated physical qualification
image. It reuses the authenticated profile-14 transport, full-fan/TMP451
fail-safe and checked CPU/cache cleanup from diagnostic v2, but pins management
version 3 and the distinct runtime paths:

- `skrillex/linux-direct-elf4-cache-v31.bin`
- `skrillex/linux-direct-elf4-cache-v31.bin.part`

Two independent clean Skrillex builds produced the same exact 2 MiB runtime:

- size: `2097152` bytes
- SHA-256: `fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e`

The digest is pinned atomically in the firmware header, host client, tests and
CI receipt. Two independent clean Exoboot builds then produced the same Nyx
image:

- size: `629101` bytes
- SHA-256: `5ad6c00fb6573f2f33cc361055aa2b0bae5abcf7a3ce731fff0068892da0ea6c`

CI checks both exact values before qualifying a physical candidate.

The v3.1 path is intentionally versioned instead of reusing the original
`skrillex/linux-direct-elf4-cache-v3.bin` name. The physical upgrade trial
proved why this is part of the safety contract: the old v3 file was a valid
canonical asset with the previous digest, so the fail-closed stager returned
`CANONICAL_MISMATCH` before accepting any bytes. A distinct v3.1 canonical and
`.part` path preserves the old evidence, begins from `MISSING`, and permits the
existing atomic write/sync/hash/rename/readback protocol without weakening the
mismatch refusal.

Standard v1 and progress v2 remain separate and retain their existing runtime
digests, paths, management versions and strict verifier. v3 keeps the same
fixed input/report ABI, asset protocol version 1, MEAPI opcodes, 137-word
snapshot, 600,000 ms deadline and immutable kernel/initramfs assets.

## MMU progress evidence

The existing `LDP2` eight-word journal layout and CRC32C are unchanged. v3
extends only its compile-selected phase ceiling:

- 17: `MMU_BEGIN`
- 18: `MMU_READY`
- 19: `MMU_FAILED`

Diagnostic v2 continues to reject phase 17 and later. A valid v3 record remains
diagnostic evidence only: it cannot turn a timeout or failed lifecycle into
PASS, and `linux_boot` remains false until a real physical Linux userspace
marker is observed. Normal successful completion still requires the unchanged
strict report and clears progress words 88 through 95 before STOP.

The cache/MMU runtime assumes the checked Exoboot handoff: BPMP cleans and
invalidates the fixed runtime/assets/input ranges before releasing cold-reset
CPU0. Firmware does not describe or authorize any broader memory map.

The follow-up runtime keeps executable code and private guest state WBWA, but
splits the 2 MiB runtime block through a dedicated L3 table. Its single 4 KiB
mailbox/input/progress/runtime-state/STOP page is identity-mapped as Normal
Non-cacheable and XN. `MAIR_EL3` is therefore pinned to `0x44ff`: Attr0 `0xff`
for Normal WBWA and Attr1 `0x44` for Normal Non-cacheable. The v3 progress
readback records the low 16 bits as `0x44ff`; ordinary mailbox stores followed
by `DSB SY` no longer depend on A57 data-cache clean visibility.

## Build and physical safety gates

The v3 image requires both `EXO_AB_TRIAL_HOLD=1` and
`EXO_CCPLEX_CHECKED_POWER=1`. It cannot be combined with the standalone v1/v2
Make selectors, profile 7 or the experimental watchdog. The watchdog remains a
parallel development track and is not a prerequisite for this bounded trial.

Deployment is limited to unconfirmed slot A while verified slot B stays
running/confirmed and journal-valid. Stage and read back A, run `ab-preflight`,
activate it only as a trial, send START once, capture status/snapshot, and let
the normal trial sequence roll back to B. If MEAPI does not return after the
bounded deadline, request a manual PicoFly reset. Never confirm A during this
qualification and never write NAND or eFuse.

Distinct host commands are:

- `profile14-cache-v3-assets-status`
- `profile14-stage-cache-v3-asset`
- `profile14-cache-v3-assets-abort`
- `linux-direct14-cache-v3-start`
- `linux-direct14-cache-v3-status`
- `linux-direct14-cache-v3-snapshot`

## First physical v3 result

The first physical Switch trial completed the strict profile-14 runtime
content: 542,408 x86-64 instructions retired in 10,541 runner calls, the
expected page fault was recovered, ELF4 was observed, the report passed all
nine predicates, `CurrentEL` was EL3, no AArch64 exception was recorded, and
mailbox word 136 contained `STOP`. The immutable snapshot SHA-256 was
`e46df76cf80e93be5ef2a0789e7c890351121820a543276bfc28b98264767ee0`.
This is real physical x86-64 execution evidence, not a Linux boot result.

The lifecycle still timed out at 600,003 ms because the polling path did not
observe STOP before checked CCPLEX shutdown. That result does not uniquely
prove failed cache visibility: the old loop slept to the deadline and then
exited without one final invalidate/read, leaving a sub-poll-interval blind
window. The v3 follow-up therefore takes exactly one additional bounded STOP
sample at the deadline, before declaring timeout. It does not extend the guest
execution by another polling period. Skrillex separately maps the single 4 KiB
mailbox/STOP page as Normal Non-cacheable so both possible causes are removed.

## Build-only v3.1 CI artifact

The Profile14 workflow keeps the already-qualified v3.1 Nyx bytes separate
from the legacy builds that follow. The Actions artifact
`exoboot-profile14-v31-build-only-<attempt>` contains only those Nyx bytes,
the v3.1 link receipt, build provenance, and their SHA-256 manifest.
The legacy link-receipt artifact remains unchanged.

Verify the archive digest against the exact Actions run and check the
recorded checkout commit and PR head independently. This archive contains
neither the Skrillex runtime nor deployment approval. A valid checksum
does not establish a physical STOP, recovery, guest boot, or permission
to stage or activate a trial.

To compare this Nyx package with the separate Skrillex CI ZIP without
unpacking either, use the pinned local verifier:

```sh
python3 tools/exoboot/verify_profile14_v31_pair.py "$nyx_zip" "$skrillex_zip" \
  --nyx-zip-sha "$nyx_artifact_sha" --runtime-zip-sha "$skrillex_artifact_sha" \
  --head "$exoboot_head" --checkout "$exoboot_checkout" \
  --run "$exoboot_workflow_run" --attempt "$exoboot_run_attempt"
```

Get the archive hashes independently from the corresponding Actions runs,
and verify the Exoboot checkout/PR head relationship in GitHub. The
Skrillex CI archive still calls its selected member v3; only the pinned
v3.1 content is accepted. The verifier emits build-only provenance. It
does not extract or run either image or approve any hardware operation.
