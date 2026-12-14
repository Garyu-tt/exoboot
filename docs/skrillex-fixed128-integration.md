# Exoboot R24 + Skrillex Fixed128

Source commits: Nyx R24 `41bc400445b4815858f3760ada1fa7d8a150902a`; Profile15 `379bdfb9ce467c7fedb960ac0943387ca6387282`; Skrillex `cb07058c1ab4fe54e91e80656cf54bb846785e12`.

Build the separate Skrillex asset from the exact source commit:

    sh tools/exoboot/build_linux_direct_runtime.sh build/linux-direct-runtime-native-fixed-cache cache-native-fixed

Expected size 2097152 bytes, SHA-256 `2d12fcc95237fa0367f076b502cf586d37bd3f64de3abd12465e0f2f9802a077`. Verify independently before staging. Firmware selects `skrillex/linux-direct-elf4-native-fixed128.bin` and an isolated .part file; the original V4 path and digest remain unchanged. The existing 8 MiB executable arena is reused. Management v4 and report ABI are unchanged; the runtime digest distinguishes the two profiles. Report equality is the upstream requirement, not hardware evidence.

Build Exoboot with `EXO_AB_TRIAL_HOLD=1 EXO_CCPLEX_CHECKED_POWER=1 EXO_R228_PROFILE15_NATIVE=1 EXO_R228_PROFILE15_FIXED128=1`. Omit the final flag for original V4. Active ACTMON is excluded from both Profile15 builds. Passive telemetry and the Nyx R24 UI are retained. Use `--profile15-fixed128` before the Profile15 MEAPI command to select the exact asset/status pin. Do not stage or START until the combined image passes CI and the physical recovery gate. No NAND writes, confirmed slot changes or deployment are part of this integration.

## R27: read-only runtime profiler

The existing `linux-direct15-native-snapshot` CLI command includes a `profiler` object; use `--profile15-fixed128` for the fixed-cache candidate. The profiler requires a verified immutable snapshot and successful job lifecycle. Job instructions per second includes firmware management time, not isolated A57 throughput. Configured arena capacity is not arena occupancy. Cache hits, misses, native blocks and synchronization counts/times remain null until a separately qualified instrumented runtime can export them. No runtime image or report ABI was changed, and no automatic USB polling or browser/GUI display is introduced in this revision.

## R28: instrumented native-cache candidate (not deployed)

Skrillex [PR #1272](https://github.com/Garyu-tt/skrillex/pull/1272), candidate HEAD `9a7b4f4b1c4a4c693c1b261db229db07a7268f2e`, adds opt-in `SKR_X64_NATIVE_PROFILE` per-call counters for native-path attempts, emitted blocks/bytes, slot replacement, full D/I maintenance and same-PE ISB, plus occupancy gauges. Ordinary Profile15 builds remain pinned to cb07058c and the existing binary digests. No transport is defined for the new diagnostic C ABI yet. Do not repin or expose these as measured device values until separately qualified runtime export and host validation exist. Hosted AArch64 CI is requested, not evidence of device execution.

## R29: diagnostic performance bus

Skrillex #1272 candidate adds a lease-protected session snapshot of 136 bytes: four little-endian u32 header fields (magic SFP1, version 1, size, saturation flags), followed by 15 u64 counters/gauges. The offline host decoder `python tools/exoboot/skrillex_profile_bus.py record.bin` validates bounds and labels the input unverified. It does not poll the device or modify the legacy 137-word report. The next integration must bind the snapshot to the runtime digest and authenticated run identity. Current runtime pins remain unchanged.

## R30: terminal mailbox extension

Instrumented Skrillex build variant `cache-native-profile` writes a separate 160-byte record at mailbox +0x400 (runtime +0x1400), within the existing non-cacheable mailbox page. It clears the extension on entry, publishes only after a passing report and before STOP, with magic written last. Header: LDP1, version 1, 40 words, input generation, legacy report CRC32C; then 136-byte SFP1 and CRC32C over the first 156 bytes. The offline decoder supports `python tools/exoboot/skrillex_profile_bus.py extension.bin --report mailbox548.bin`. The decoder correlates generation, CRC, job completion, calls and retirement but cannot attest physical provenance. BPMP capture and MEAPI binding are deliberately disabled until the new runtime binary has a verified distinct digest. Neither the existing report nor the deployed Fixed128 pin is changed.

## R31: guarded BPMP capture candidate

Skrillex c4d8a97 passed all three CI workflows and reproduced the profile binary SHA-256 `bfb110761c61edf4eecc09a7b470040e9e8704d3c3967026eb0de6009142e493`. The independent `EXO_R228_PROFILE15_PROFILE=1` selector requires native checked-power nonconfirming trial and excludes Fixed128 selection. It pins a distinct asset/part path. BPMP clears the extension before CPU start, copies it only after STOP, checked CPU powergate, final cache invalidation and verified asset identity, and validates the legacy receipt plus extension CRC and counter bounds. An invalid extension remains unavailable and does not alter the legacy verdict. No MEAPI exposure or UI activation yet; this is not physical qualification.

## R32: authenticated read-only profile receipt

Management opcode 0x21e accepts only a run ID and returns a 264-byte immutable receipt (version/run, pinned runtime SHA-256, legacy snapshot SHA-256, extension SHA-256, 160-byte terminal extension). Existing admin HMAC request gate and quarantine restrictions apply; no live MMIO or new execution is performed. The CLI `linux-direct15-profile-snapshot` verifies the pinned diagnostic identity, the legacy snapshot/lifecycle, extension hash, CRC and cross-counter consistency, then rereads status. This identifies the device report within the management session, not hardware attestation. No new START or asset staging command, no web polling, and no physical deployment are introduced.

## R33: monitor UI

The diagnostic Nyx Home page adds a scrollable terminal receipt section with 15 exact decimal counters and a hit-attempt ratio. Normal firmware is unchanged by the compile gate. The loopback gateway and desktop KVM web observer accept `--runtime-profile` to request the verified receipt once per USB session; refusals are retried no sooner than 30 seconds. HTTP reads cached values only. The browser shows 64-bit counts as decimal strings/BigInt, separately from live hardware history. Session reset clears the receipt; demo mode never advertises a physical result. No new device execution or firmware install occurs. The optional USB read is sequential and may delay frame/input servicing; no physical latency acceptance yet.

## R34: intermediate runtime snapshots (experimental)

Skrillex candidate `a74183022f2e2abca6ff9e2e30c363030da95718` adds `cache-native-live`, independent of all existing pins. A 176-byte record at mailbox +0x500 carries an odd/even sequence, generation, generic timer counter/frequency, 15 SFP1 counters and CRC32C. Publication occurs at first completed runner call, every 256 calls and the terminal boundary. No snapshot is emitted while a single runner call remains in progress. The first coarse call may therefore have no intermediate samples. `skrillex_live_profile.py` validates two identical captures and computes interval guest IPS and hit-attempt ratio, explicitly offline and unverified. Timer access, frequency, BPMP cache visibility, overhead and same-run identity require physical validation. No USB polling is enabled during the existing quiesced Profile15 job. No runtime digest or firmware selector is changed; the existing 31 hardware metrics and terminal receipt UI remain unchanged.

## R35: bounded BPMP collector

Live candidate Skrillex SHA-256 `1d6529f6ab67fa009cf55bf983806748eee04e61ff5a29a63809a91f0e39c530` was built by successful CI for a741830. The new `EXO_R228_PROFILE15_LIVE=1` compile-only selection requires Profile15 Profile and has its own asset path/pin. BPMP retains the most recent 32 stable 176-byte records (5632 bytes payload) plus 28 bytes ring metadata. At most one attempt per 250 ms during the existing STOP poll, with a cooperative 2 ms cache-read budget; each of two reads invalidates only six addressed 32-byte lines. Cache operation uncertainty quarantines the job and existing transaction cleanup still stops CPU and invalidates cache. Invalid, duplicate and regressing records do not replace valid samples. History is marked ready only after the final immutable record matches the terminal receipt. USB remains quiesced; no new host START/staging selector, history export, or UI is enabled. No image is published for deployment. Hardware visibility/latency and exact timer rates remain unqualified.

## R36: post-job runtime history export

MEAPI 0x21f reads immutable retained records in pages of at most two (308 or 484 bytes), bound to run ID and the runtime, terminal snapshot and extension digests. The host validates page accounting and monotonic records, then checks final counters against the terminal receipt. CLI `linux-direct15-live-history` returns graph data; `--runtime-live` enables one retrieval per USB session in the loopback gateway and KVM web observer. Between history pages the USB owner services existing control callbacks. Four browser graphs show IPS, hit-attempt ratio, occupied slots and resident bytes against elapsed timer time, explicitly as post-job history. No changes to live USB ownership or ordinary runtime pins. Nyx retains its terminal view; native history graphs and physical qualification remain pending.

## R37: Nyx native history dashboard

The live trial build adds four read-only plots below the terminal metrics: guest IPS, hit-attempt ratio (basis points), occupied slots and resident code bytes. The integer graph model verifies every retained record and interval, places samples by elapsed generic timer ticks, preserves missing rates, and refuses overflowing arithmetic. It uses existing LVGL draw callbacks, no extra hardware polling. Only terminal-matched successful job history is displayed. No firmware deployment or physical rendering acceptance.

## R38: stage timing analysis

Timed runtime cbfe8f6 passed all three Skrillex CI workflows, binary SHA-256 `ec7f392411fddfecade3e280ab75f665ffefd5aad5cb470e05c3f2c9406cd62c`. The isolated EXO_R228_PROFILE15_TIMED selector retains the checked trial lifecycle. BPMP accepts a 100-byte stage receipt only after terminal capture and cross-checks its counts with the native profile. Read-only opcode 0x220 returns 236 bytes including run ID and four SHA-256 identities. CLI `linux-direct15-stage-timing` reports totals, averages and shares of four measured stages; it does not attribute unmeasured MMU/system/management work to any stage. Timing overhead and physical timer accuracy are not calibrated. No deployment, new START, staging or changes to the old pins.

Timed dashboard: `--runtime-timed` in Web-IPMI/KVM reads one validated stage receipt per USB session, mutually exclusive with `--runtime-live`. It renders four measured-share bars; Nyx shows per-stage ticks, counts and percentages. Timed mode's retained-history host export is not enabled by this flag. Physical rendering and measured overhead remain pending.
