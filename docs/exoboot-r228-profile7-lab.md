# R228 profile 7 no-loader hardware lab

This is a deliberately narrow physical-Switch checkpoint. It runs the pinned
R228 AArch64 Skrillex runtime with the original systemd-boot 262.2 image in
profile 7, then returns the complete 320-word mailbox over authenticated MEAPI.
An exact pass means only that systemd-boot returned because no loader entry was
present. It is **not** evidence of a menu, x86-64 kernel entry, initramfs,
Linux, or userspace execution. The physical trial evidence below records the
actual Switch run separately from host/QEMU and firmware-build qualification.

The path is compiled out of normal firmware. A lab build requires both
`EXO_R228_PROFILE7_LAB=1` and `EXO_AB_TRIAL_HOLD=1`, is incompatible with
`EXO_MEAPI_WDT_EXPERIMENTAL=1`, and must use the checked CCPLEX power helper.
The intended build is:

```sh
make -C nyx -j2 EXO_AB_TRIAL_HOLD=1 EXO_R228_PROFILE7_LAB=1 \
  EXO_CCPLEX_CHECKED_POWER=1 EXOBOOT_LINK_MAPS=1
```

The lab image is only eligible while unconfirmed slot A is running and the
confirmed slot remains B. The probe never confirms A. Ordinary builds from
current master `c61eb73d8915b4ef85be983bf6572b1fe68374c1` and the original
integration base `f6e5f501476a73b5bdab08dd2557d6ab990bab0e` were compared to
the pre-integration baseline: every `output/nyx.bin` was 605149 bytes with SHA-256
`7a2d5fa91e9fa536943401a3cd9bc94d6ca89806684c9e97e3759372cffba950`.

## Pinned inputs and exact result

The local source audit used Exoboot `4e8239e8ca39ce5ed4431f8b7c993e4cfb81e19d`
and Skrillex `c46b914ff468c95183df820b7512afc0bc60b4e6` under
`C:\Users\mIrbI\Codex-Switch-R228`. The accepted files are:

| Input | Size | SHA-256 |
| --- | ---: | --- |
| `ccplex-real-r228.bin` | 2097152 | `846e1b195f4b9bce30c20f93b678bfd55573633c226262c3099ba6d69f5e7bcd` |
| original `BOOTX64.EFI` | 160256 | `08a90dd9953adf1e8da62c8c71505e35bba1e1f107bf5c3fd0fef115055d0035` |

The exact physical 1280-byte profile-7 mailbox has SHA-256
`fd5580d4c538308bc48e0907405e72f8e258ef0660cc9018312bc2527acd235d`.
It retains the Switch EL3 entry observations in words 18, 28 and 30
(`CurrentEL=12`, original `CPTR_EL3=0x400`, SIMD probe passed). The old
host-only fixture had zeros in those words because it entered `worker_c`
directly and therefore could never produce an exact physical pass.
The firmware and host both reject any one-word difference. Its bounded console
record is 113 bytes, including CRLF:

```text
../systemd/src/boot/boot.c:3469@run: No loader found. Configuration files in \loader\entries\*.conf are needed.
```

The exact target predicate and all 320 reference words live in
`exoboot/remote/r228_profile7.h`. `tools/exoboot/meapi_admin.py` independently
checks the SHA-256 of the reassembled little-endian record. A `DIFFERENT`
result still returns all 320 words; it must not be relabelled as a pass.

## Ownership and memory boundary

The two-MiB runtime image and 1436-byte (`0x59c`) job record are placed in the NOLOAD
`.r228_lab_bss` section after ordinary BSS. The runtime buffer supplies
4096-byte input alignment. On the target ARM ABI the checked-power report is
16 bytes; all raw report and job offsets are compile-time assertions. The
24-byte MEAPI report is six manually serialized little-endian words, never a
raw struct copy. The linker and CI additionally require the exact
`0x20059c`-byte image-plus-job lease. Linker assertions require the lease to
follow ordinary BSS, remain at most `0x202000` bytes, and end no later than the fixed
Nyx heap boundary `0x82000000`. Startup clears the section through
`__bss_end`. The same section is empty in a default build and does not move
`__bss_end`.

The start operation is admitted only after an authenticated challenge and HMAC
request. The v2 host first requires a read-only `IDLE` v2 status preflight, so
it will not send the mutation to a v1 lab image. The mutation request itself
contains the exact protocol version and timeout; firmware rejects legacy
four-byte, wrong-version and wrong-timeout requests before scheduling the
action. Its ACK is transmitted before the action becomes runnable. Nyx then
retires the MEAPI USB session, releases screen data and USB DMA ownership, and
checks the shared USB owner, phase, PHY and DMA-quiesced state before touching
CCPLEX. SD is mounted only long enough to read and hash the two pinned inputs.
No arbitrary address, image, path, profile or timeout is accepted.

The checked CCPLEX start must bound RAM-repair polling and verify its rail,
clock, reset-vector and reset state. A successful launch gets one fixed
30000-ms observation window. The pinned runtime returns from `worker_c` into a
permanent `WFE` loop, so completing before the deadline cannot run past the
tested program. Before release, a checked BPMP cache transaction
clears stale terminal events, issues the exact clean/invalidate-way request,
and waits with both a 10000-us deadline and 100000-read cap. Cleanup always asserts reset and attempts to
powergate CE0, C0NC and CRAIL, disable the CPU clock and PMIC, then invalidates
the BPMP cache through the same fresh bounded transaction before copying the
mailbox. Cache error, deadline, read fault, stopped clock or poll exhaustion
has a distinct CLEAN/INVALID error and enters status-only quarantine. An uncertain checked cleanup is a
quarantine condition: firmware does not invalidate or read the possibly-live
runtime image. It first fixes `FAILED` plus both checked-power reports, then
re-establishes only authenticated status service. All mutations and a second
start are denied; `R228_READ` retains its `COMPLETE` gate and therefore cannot
read a quarantined failed job. Manually reset with PicoFly after collecting
status. There is one start attempt per boot and no automatic retry.

The pure transaction is `exoboot/core/p0_bpmp_cache_checked.h`; the MMIO
adapter is `bpmp_p0_cache_maintenance_checked()` in `bdk/soc/bpmp.c`, exposed
only by the lab observer gate. `tests/exoboot_p0_bpmp_cache_checked.c` injects
stale DONE/ERROR, a stuck clear, completion error, deadline, stopped clock,
poll-limit and unreadable/disabled-cache cases. P0 CI runs it with UBSan and
compiles the adapter for ARM; the lab firmware job also requires the checked
cache and CCPLEX symbols and rejects a legacy cache relocation in the R228
wrapper.

## Authenticated asynchronous protocol

The new management operations reuse the existing MEAPI challenge, nonce,
generation and HMAC envelope:

- Every transfer is a fixed 536-byte slot: six little-endian header words
  (`magic`, `channel`, `generation`, `sequence`, `payload_length`, `crc32`),
  at most 512 payload bytes, then zero padding. IEEE CRC32 covers header bytes
  0–19 plus the payload and excludes the CRC field at bytes 20–23.
- `HELLO` establishes a fresh nonzero generation. `CHALLENGE` returns a 32-byte
  nonce. Each later request appends
  `HMAC-SHA256(key, nonce || LE32(generation) || LE32(sequence) || body)`.
  Existing MEAPI replies are generation/sequence-correlated and CRC-protected;
  they do not add a second response HMAC.
- Reply payload offsets 0, 4 and 8 are `status`, value A and value B; returned
  data begins at reply payload offset 12 (absolute frame byte 36).

| Opcode | Operation | Reply |
| ---: | --- | --- |
| `0x211` | `R228_START` | request: version 2 + timeout 30000 ms; matching receipt, then disconnect |
| `0x212` | `R228_STATUS` | fixed 176-byte immutable job record |
| `0x213` | `R228_READ` | 1–120 words from the completed 320-word snapshot |

Status data contains eight little-endian words at offsets 0–31 (`version`,
`state`, `run_id`, `verdict`, `error`, `elapsed_ms`, `mailbox_words`,
`timeout_ms`), followed by runtime SHA-256 at 32, loader SHA-256 at 64 and
snapshot SHA-256 at 96. The start checked-power report begins at 128 and the
stop report at 152; each is six words (`result`, `phase`, `repair_wait`,
`failures`, `mutations`, `flags`). States are `0 DISABLED`,
`1 IDLE`, `2 RUNNING`, `3 COMPLETE`, and `4 FAILED`; verdicts are
`0 NONE`, `1 EXACT_NO_LOADER`, `2 DIFFERENT`, and `3 ERROR`. Current pre-launch
errors distinguish wrong trial state, live USB/DMA ownership, SD mount,
runtime read/hash, loader read/hash, linker address, and snapshot-hash failure.
They also reject a changed UI/provisioning precondition between ACK and action.
Checked cache clean/invalidate and power errors are kept distinct from mailbox
verdicts. The final 48
bytes contain fixed start and stop reports: result, phase, bounded-wait result,
failure mask, mutation count, and release/stop-attempt flags. A completed run
requires the exact verified lifecycle (`RUNNING/OK`, then `STOPPED/OK`); a
failed or uncertain cleanup cannot be mistaken for mailbox evidence. Target
elapsed time uses unsigned millisecond subtraction (safe across one counter
wrap); the host accepts a completed fixed-window job only in 30000–35000 ms.

The host reads chunks `0+120`, `120+120`, and `240+80`, validates their SHA,
then rereads status and requires it to be byte-for-byte stable. Firmware and
host exact verdicts must agree.

## Physical trial evidence: 2026-12-13

Verified trial slot A ran lab Nyx SHA-256
`2805524b38b0c622bb75f5a39e7d11eb094a30ac0c7c0ca27492b07306fc1546`
while confirmed B remained intact. The job verified runtime SHA-256
`846e1b195f4b9bce30c20f93b678bfd55573633c226262c3099ba6d69f5e7bcd`
and loader SHA-256
`08a90dd9953adf1e8da62c8c71505e35bba1e1f107bf5c3fd0fef115055d0035`.

Checked power start stopped after 5 ms with only failure bit `0x80`
(`EXO_P0_CCPLEX_FAIL_REPAIR_REQUEST`). Its report had `repair_wait=INVALID`,
`release_attempted=false`, verified phase `STOPPED`, and no quarantine. Thus
the reset vector, reset release, runtime, mailbox, EFI and Linux were not
reached. The old adapter could return this failure for an already asserted
level `RAM_REPAIR_STS` or an isolated all-ones read. Surrounding verified
readbacks and clean stop make the level-DONE rejection the dominant diagnosis,
although the old report did not retain raw before/after values. The checked
path now reissues the exact request for either readable initial level, still
rejects all-ones before or after the write, and retains its bounded wait and
full cleanup.

After the two authorized A attempts, sequence 21 returned to confirmed B and
cleared the trial slot. MEAPI reconnected normally. No manual reset, NAND
write or eFuse operation was needed.

The repaired image SHA-256
`21937992786dedbe8878323d5bf8d46e76c6a584adafe22a9effc65119ee32ef`
then ran as trial A while B remained confirmed. Checked start reached `RUNNING`
with no failure bits, released reset, and checked stop returned `STOPPED/OK`
with no quarantine. After 15006 ms the immutable mailbox SHA-256 was
`c774ae170b1df1bb947f90ef1be90dbd08c8df97d59872c61b51e3d0e19fd933`.
It was a coherent in-progress checkpoint: stage 9, generated x86-64 PC
`0x4dc622`, 7626 dispatches versus 11897 in the terminal fixture, no terminal
marker and no transcript. More than 83% of the final cache misses were already
complete and no exception or terminal error was present. This is physical
execution evidence, not a semantic mismatch. Version 2 therefore extends only
the fixed observation window to 30000 ms and corrects the exact fixture for
the deterministic EL3 entry words; pinned inputs and power lifecycle are
unchanged.

## Controlled lab sequence

The following is an operator procedure, not an automatic test. Keep confirmed
slot B and its recovery image untouched. Do not write NAND or eFuses.

1. Provision `exoboot/usb-mux-test.bin`, `exoboot/meapi-admin.key`, the USB ID,
   and `skrillex/BOOTX64.EFI` on SD. Verify the loader size and hash above.
2. Stage the exact runtime into the additive candidate path. The existing EXR
   command publishes `exoboot/usb-skrillex.bin` only after source/readback SHA
   agreement and refuses to overwrite an existing candidate:

   ```sh
   python tools/exoboot/usb_control.py --vid VID --pid PID \
     stage-runtime:C:\path\to\ccplex-real-r228.bin exit
   ```

3. Activate the reviewed Nyx image as trial slot A through the existing A/B
   preflight/activation path. Confirm with authenticated `ab-status` that
   `confirmed_slot` is `B`, `trial_slot` is `A`, and `running_slot` is `A`.
4. Check that the lab job is `IDLE`, then issue exactly one start:

   ```sh
   python tools/exoboot/meapi_admin.py --vid VID --pid PID --key KEY r228-status
   python tools/exoboot/meapi_admin.py --vid VID --pid PID --key KEY r228-start
   ```

   A successful receipt precedes USB teardown. Do not retry `r228-start` if
   transport state is uncertain.
5. After the 30-second window and USB re-enumeration, reconnect explicitly and
   fetch the immutable evidence:

   ```sh
   python tools/exoboot/meapi_admin.py --vid VID --pid PID --key KEY r228-status
   python tools/exoboot/meapi_admin.py --vid VID --pid PID --key KEY r228-snapshot
   ```

   If status is `FAILED` with a quarantined checked-power report, save that
   immutable status; snapshot reads and all mutations are intentionally denied.
   Then manually reset instead of sending another command.

6. Save the JSON, firmware hash, input hashes and A/B status together. Record an
   exact result only as `R228 profile7 no-loader checkpoint`; record a different
   snapshot verbatim for diagnosis. Neither outcome is a Linux-boot claim.

If MEAPI does not return, use the authorized manual PicoFly reset and boot the
still-confirmed slot B. Do not attempt a second mutation on the lost session.
The probe contains no NAND, eFuse, arbitrary-memory, or automatic A/B-confirm
operation.

## Host gates

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror \
  tests/exoboot_r228_profile7.c -o /tmp/exo-r228-profile7
/tmp/exo-r228-profile7
cc -std=c11 -O2 -Wall -Wextra -Werror -Wpedantic \
  tests/exoboot_p0_bpmp_cache_checked.c -o /tmp/exo-r228-cache
/tmp/exo-r228-cache
python3 -B tests/test_meapi_admin.py
```

CI additionally compiles `tests/exoboot_meapi_link.c` twice. The default build
denies opcodes above the watchdog status command; only the explicit lab compile
admits the three R228 operations to the authenticated admin dispatcher.
