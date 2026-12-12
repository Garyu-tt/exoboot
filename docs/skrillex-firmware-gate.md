# Firmware and interoperability gate

This stage builds Exoboot with the upstream devkitPro ARM toolchain, including
the existing Nyx targets, verifies upstream size bounds and saves the output.
A separate wire test compiles Exoboot's actual producer with the independently
implemented Skrillex receiver. The exact receiver commit comes from the
[firmware gate workflow](../.github/workflows/skrillex-firmware.yml); record it
from the raw checkout log alongside the Exoboot source revision.
It tests distinct machines, no code-byte mutation, invalid version and stale slot.
The toolchain container uses a dated tag, not an immutable digest; compiler
version and firmware hashes are recorded. No physical device is touched.
Firmware artifacts are experimental and not approved for installation.
The archive contains `BUILD_INFO.txt` with the checked-out Exoboot commit,
workflow run and compiler, and `SHA256SUMS` for the three boot binaries and
three `.bso` modules. Run
`sha256sum --strict --check SHA256SUMS` in the extracted artifact directory
to check file integrity. These records are not a hardware result or signature.
A real BPMP-to-A57 launcher, board initialization and runtime image placement
still require implementation and hardware validation.

## Separate evidence levels

- **Firmware build:** record the Exoboot source tree, toolchain version, size
  checks, firmware hashes and artifact link. Building BPMP and Nyx is not
  evidence that they start Skrillex on a device.
- **Host wire:** record the Skrillex pin and the V1 producer/receiver result.
  This confirms the selected path and trailer bytes only, not ownership of
  any target memory or a guest instruction retiring.
- **Physical target (not yet qualified here):** the first useful comparison
  needs an unchanged native-disabled baseline, the selected launch profile,
  a launch-bound reservation and entry observation, and a verified native
  recovery path. A host, QEMU or ARM64 runner is not a substitute. Do not
  mark target acceptance from either of the checks above.

For the disabled native path and what the V1 trailer does and does not carry,
see [Optional Skrillex mode](skrillex-mode.md).


## Target recovery: what must be observed

The existing [BPMP payload route](https://github.com/Garyu-tt/exoboot/blob/3e804c283210097a85d5fe94fb6c32ad7171d7e6/bootloader/main.c#L155-L232)
patches a V1 trailer in RAM when a machine is selected, then transfers control
through the normal payload entry. That path does not call the separate
[Cortex-A57 start helper](https://github.com/Garyu-tt/exoboot/blob/3e804c283210097a85d5fe94fb6c32ad7171d7e6/bdk/soc/ccplex.c#L66)
and does not establish runtime memory ownership. Do not use the A57
`ET_REL` artifact as the input to this payload path.

[Invalid opt-in configuration](https://github.com/Garyu-tt/exoboot/blob/3e804c283210097a85d5fe94fb6c32ad7171d7e6/bootloader/main.c#L940-L952) and
[a returning payload launch](https://github.com/Garyu-tt/exoboot/blob/3e804c283210097a85d5fe94fb6c32ad7171d7e6/bootloader/main.c#L1036-L1043)
take error/exit paths, not an automatic native boot. The native route is
classified separately. Treat these as three separate acceptance observations
on an authorized target, all **NOT RUN** in this source review:

1. An unchanged native-disabled (`skrillex=0`) entry uses its native path.
2. A rejected opt-in entry never records A57 entry, guest execution or a
   successful handoff. Record the actual refusal and whether the boot menu
   or recovery control remains available.
3. After that refusal, a separate native-disabled launch succeeds on the
   same target. Record the source revisions and outcome of both attempts.

A successful native retry demonstrates recovery after the selected refusal,
not automatic fallback or recovery after an executing guest.

## Matched source evidence, not a combined build (2026-12-12)

| Evidence | Exact build source | Workflow and artifact ID | Archive SHA-256 |
| --- | --- | --- | --- |
| Experimental Exoboot firmware | `b94e9404452a9a94fe11a77ea67ac5744c792a80` | [48913476134](https://github.com/Garyu-tt/exoboot/actions/runs/48913476134), `16589751913` | `d4f83d06f0abb20de9ee4d765eb1cd2d985009d059dfff0752e8c56e853e7b1e` |
| Skrillex Cortex-A57 relocatable object | `cae5020e4f71d6447026d80b9a804879bf14494f` | [48915126242](https://github.com/Garyu-tt/skrillex/actions/runs/48915126242), `16589863241` | `f1c2a5b6356dab281d134c988ac83c0e4967f99c1b163977f67e50796ce9bc65` |

The archived objects have different purposes. Compare each archive hash on
the download and its own `SHA256SUMS` after extraction. The V1 wire job
above uses Skrillex `1ec6b021879e220d9e1e18f8cd00e564f807cdae`. The
receiver source and header match the files at the A57 artifact's revision,
but the job does not link or invoke the A57 object from the firmware.

The A57 artifact is `ET_REL` with no entry and no board-owned platform
memory functions. The archived CPU slice still includes the file
`source/x86_lift.c`, marked `GPL-3.0-or-later` at that revision. This is
more than the handoff-only scope described in the
[Skrillex license note](https://github.com/Garyu-tt/skrillex/blob/cae5020e4f71d6447026d80b9a804879bf14494f/docs/exoboot-handoff-license.md).
Keep the inputs separate pending the final combined-build license and
platform review. These checks do not authorize selecting, installing or
launching either artifact on a device. The actual A57 entry, ownership,
native recovery and guest execution remain NOT RUN.

## AMD64-only Cortex-A57 diagnostic boundary

The post-merge [Skrillex host run 48918609060](https://github.com/Garyu-tt/skrillex/actions/runs/48918609060) at `1386e7831cc9f6c891296fce876fe66ccd7e016c`
uploaded the separate `skrillex-a57-amd64-only-NOT-FIRMWARE-1` archive
(ID `16592387663`, archive SHA-256 `133fe51707b5655903f7c5c4f5efc2f575d003228f244e84c11d2f55c85ff05f`).
Use its own `SHA256SUMS` for the files after extraction. Its recorded scope
contains nine files annotated `GPL-2.0-or-later`; this is source inventory,
not a combined-build licensing decision. The older mixed archive above is
neither replaced nor interchangeable with this diagnostic.

The V1 receiver and declaration at that revision are byte-identical to the
unchanged wire pin above. The host test of the Exoboot producer at
`75623d468830cd0d73c7f16e2cb6ea9b738af940` against that receiver passed with UBSan. The separate native ARM64
Linux CI runner also linked the exact AMD64-only object into a host process:
V1 decoding and scalar AMD64 evaluation passed; emitted Arm code was not
executed. The archived object itself has no entry and excludes the Linux
test executable. No Exoboot runtime pin, platform code, or target settings
changed. The board-owned entry and memory contract, native recovery, and
Switch execution remain unverified.

### Verify the archive with relocation reports

The earlier archive `16592387663` remains historical evidence. It predates
`SECTION_LAYOUT.txt` and `RELOCATIONS.txt`, so the current offline verifier
rejects it even when the historical ZIP hash is correct.

For the current diagnostic format, use the AMD64-only Cortex-A57 archive
`16593826268` from [Skrillex run 48922093014](https://github.com/Garyu-tt/skrillex/actions/runs/48922093014).
Save it as `a57-current.zip`, then from the Skrillex source tree run the
[offline verifier at the recorded revision](https://github.com/Garyu-tt/skrillex/blob/cf8d6200c04ead48a32f1af3c8f680386847f876/tools/verify_preos_archive.py):

```sh
python3 tools/verify_preos_archive.py a57-current.zip \
  --sha256 71d939353e854c0ecaecbafadc4e73deb2fa6bedf78b453f0eeade56308e257a \
  --source-head cf8d6200c04ead48a32f1af3c8f680386847f876
```

A successful check verifies correspondence to this exact CI output without
extracting or running it. If the artifact has expired, use a new diagnostic
run and its own SHA-256 and source revision; do not reuse these pins. This
archive does not supply a platform-owned entry, establish memory ownership,
or authorize installation. Native recovery and physical execution remain
**NOT RUN**.

### Closed AMD64 object with plain RAM helpers

This is a separate build diagnostic, not a replacement for either archive
above. [Skrillex run 48924809976](https://github.com/Garyu-tt/skrillex/actions/runs/48924809976)
at `9117f3140a8450154c864dffa54dc3cd019e68f9` published
`skrillex-a57-amd64-closed-NOT-FIRMWARE-1` (artifact `16595111225`, ZIP
SHA-256 `acc897b87c66897cdeeb529a77dfc3963a934503a4abfbcea6efc3d5f59b6817`).
The `skrillex-preos-amd64-closed.o` member is 62,272 bytes, SHA-256
`e5a8b09550664e116e1f3ff36f02f94b28a31955c2ac4870c6787a03dd3b152f`.
The object and six static reports match the PR artifact byte for byte;
the build metadata and checksums reflect their different run/revision.

This AArch64 `ET_REL` has no entry and no undefined symbols. The 466
recorded relocations are still for a later link; the artifact size is not
a memory reservation or a target load map. The ten tagged source inputs
include only the AMD64 scope plus ordinary RAM helpers.

Save the exact closed ZIP above as a57-closed.zip. From the Skrillex checkout,
use the [verifier with the explicit closed profile](https://github.com/Garyu-tt/skrillex/blob/7edc76d0554a8ddd7e395e6c58ddc99edc8695af/tools/verify_preos_archive.py)
at revision `7edc76d0554a8ddd7e395e6c58ddc99edc8695af`.

```sh
python3 tools/verify_preos_archive.py a57-closed.zip --closed \
  --sha256 acc897b87c66897cdeeb529a77dfc3963a934503a4abfbcea6efc3d5f59b6817 \
  --source-head 9117f3140a8450154c864dffa54dc3cd019e68f9 \
  --built-commit 9117f3140a8450154c864dffa54dc3cd019e68f9
```

Without the flag, the verifier still expects the regular AMD64-only archive.
This checks the pinned ZIP without extracting or running the object. Do not
reuse the hashes or revisions for a replacement artifact.

No runtime pin, boot route, or platform ownership changed. The witness
ran in Linux on an A57-targeted host build; board-owned memory, cache/MMU
handoff, physical execution and native recovery remain **NOT RUN**.

### Emitted ARM64 instructions executed on a Linux host

[Skrillex run 48929228695](https://github.com/Garyu-tt/skrillex/actions/runs/48929228695)
at `ea287884c03863aec00d27680cfc2817144bc667` ran a separate Linux test
linked with the exact closed AMD64 object. On ARM64 it executed the emitted
code from a fixed four-instruction AMD64 register-only block and matched all
16 registers, the next guest PC and exit state against the interpreter. On
x86-64 the same witness verified refusal without invoking the emitted code.
This extends the earlier emit-only evidence; it does not change that archive.

The Linux harness still owns the writable-to-executable mapping. It is not
an Exoboot launcher or a board-owned memory or cache/MMU contract. The same
guest result on Switch, native recovery and GRUB-to-Arch remain **NOT RUN**.

## Board ownership gap at P0

The [memory map](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/memory_map.h#L50-L58) describes an IPL heap, but the existing
[heap initializes a base only](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/mem/heap.c#L26-L53) and
[adds adjacent blocks without checking an arena end](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/mem/heap.c#L103-L114).
Its nominal size is not evidence of an exclusive, bounded A57 reservation.
The experimental runtime must obtain its own bounded claim, not interpret
a successful `malloc` or the static map as permission to run or reuse RAM.

[CPU0 start](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/soc/ccplex.c#L66-L127) neither acquires exclusive ownership nor
acknowledges entry; its RAM-repair wait has no timeout. The
[SMMU helpers](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/mem/smmu.c#L122-L159) also start and [power-gate CPU0](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/soc/ccplex.c#L129-L163),
including from the [TSEC emulation path](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bdk/sec/tsec.c#L146-L156). Their fixed wait is
not an execution acknowledgement. The [HOS](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bootloader/hos/hos.c#L1121-L1128) and
[L4T](https://github.com/Garyu-tt/exoboot/blob/b1ddc0c6932d5f00d60d893126773987cc53a481/bootloader/l4t/l4t.c#L1164-L1181) paths use CPU0 as a native boot transfer, not as a
temporary call with return to a live BPMP boot menu.

The platform adapter must serialize these owners from reservation through
confirmed cleanup, then explicitly release CPU0 and test a separate native
retry. A timed-out or unreadable acknowledgement must not count as that
release. The source review changes no allocator, boot path or protection;
physical entry, cleanup and native retry are **NOT RUN**.

## Revision-specific first board receipt

Select one verified revision for the first run, not an interchangeable
"Tegra X1" target. The [existing CPU0 power paths](https://github.com/Garyu-tt/exoboot/blob/b7cf90e9f740a4a4a3cbb63f0ea7e967e722d83d/bdk/soc/ccplex.c#L31-L65)
both start CPU0, but use MAX77621 (`REGULATOR_CPU0`) on T210 and MAX77812
(`REGULATOR_CPU1`) on T210B01, with different shutdown paths. An observation for either revision cannot qualify the other.
The existing [PMIC helper](https://github.com/Garyu-tt/exoboot/blob/b7cf90e9f740a4a4a3cbb63f0ea7e967e722d83d/bdk/power/max7762x.c#L135-L146)
can exhaust retries without returning that failure. Neither its return code
nor any host Linux witness constitutes physical power or cleanup evidence.

| Gate | Required evidence | Refuse if |
| --- | --- | --- |
| Before any guest launch | Exact build and board revision, new attempt and reservation generation, exclusive CPU0/RAM/I2C/cache ownership and a separately preserved Native recovery route | Unknown revision, existing owner, no bounded reservation, or absent recovery baseline |
| Before starting each I2C transaction | Fresh controller configuration completed and controller idle under the exclusive bus owner | Configuration timeout or busy/unreadable controller; do not start the transaction |
| Before releasing CPU0 reset | Checked transaction and fresh PMIC/rail readback validated for the selected board revision | Transport failure, PMIC NACK, exhausted retry, or missing/mismatched rail readback; never clear reset or publish READY |
| Before guest execution | Board-observed power, bounded repair and cache completion, CPU0 entry, and matching native return receipt before the fixed translated AMD64 test | Reset release without entry/receipt, stale identity, invalid cache result, or missing coherency/visibility proof |
| After any possibly applied power change | Verified reset/quiescence, reconciled affected rails, no pending controller/cache/DMA access, and confirmation that the previous owner can resume | Timeout, missing or stale cleanup observation, or unverifiable ownership; keep resources quarantined and do not attempt Native retry |
| Independent Native retry | A separate attempt after verified cleanup, on the same revision, using the preserved Native path | Same failed attempt, inability to verify cleanup, or no evidence Native runs independently |

A future test must distinguish failure before power, failure after a partial
power change, and failure after CPU0 is released; none implies another system
is safe to start. Host faults are useful before device testing; never induce
these on a physical board before the recovery procedure is accepted. The
current I2C5 observer is read-only and has no caller. It does not start the
transaction, verify actual regulator state, or recover the controller.

Record build IDs, board revision, stage, return code, exact attempt identity,
cleanup result, and the independent Native outcome without storing device
identifiers or credentials. A TAP stream or Linux result is not a physical
receipt. Publish all unexecuted stages as **NOT RUN**; keep `skrillex=0`.

## Packet completion and physical STOP

The existing [Exoboot packet path](https://github.com/Garyu-tt/exoboot/blob/fbad947aa514b82c6e58931c8e939d949709646a/bdk/soc/i2c.c#L324-L367)
uses the transmit byte count and the receive FIFO, then waits and clears the
mode bits. Neither the count, the delay, nor clearing the mode bits is a
physical STOP observation. Do not use this path alone to publish the P0
PMIC byte or to certify controller quiescence.

The upstream Tegra driver at Linux v6.12 distinguishes the requested bus
ending in its [packet header](https://github.com/torvalds/linux/blob/v6.12/drivers/i2c/busses/i2c-tegra.c#L1153-L1178)
and [message sequence](https://github.com/torvalds/linux/blob/v6.12/drivers/i2c/busses/i2c-tegra.c#L1383-L1407).
Its [completion handler](https://github.com/torvalds/linux/blob/v6.12/drivers/i2c/busses/i2c-tegra.c#L866-L945)
separates packet completion from NACK, arbitration loss and bus-clear
recovery; completion may precede receive DMA. This is a software reference
for conditions to separate, not a board-level guarantee that the STOP
condition occurred on Switch.

For the first owned experiment, correlate the requested end of the
final message, a completion observation attributed to that exact
transaction, a complete staged byte, and a separate idle observation.
Do not publish after an intermediate packet or on stale completion,
NACK, arbitration loss, bus recovery, timeout or unverified cleanup.
Before treating the first receipt as physical evidence, validate that
the observations correspond to the actual final STOP and idle bus on
the exact board revision. An electrical trace of that transaction is
an independent check; matching interrupt bits alone do not certify it.
Keep the byte private on failure. No forced recovery, register writes
or default-path changes are enabled by this document.

## P0 witness source inventory, before target linkage

The pinned [Skrillex source](https://github.com/Garyu-tt/skrillex/tree/d2fd556cfb37dc9de9f990c87dc328d87746bdfc)
was rebuilt as a freestanding **x86-64 relocatable witness**, not as Switch
firmware. The six compiler dependency files record 13 repository inputs
below. Every input was matched to its Git blob and its own SPDX declaration.
The Makefile blob is `1bee671a3ff51068ce6e698c5ac38f726b7df7e5` and the repository
[LICENSE](https://github.com/Garyu-tt/skrillex/blob/d2fd556cfb37dc9de9f990c87dc328d87746bdfc/LICENSE)
blob is `f288702d2fa16d3cdf0035b15a9fcbc552cd88e7`.

| Repository input | Git blob | SPDX in file |
| --- | --- | --- |
| `include/skrillex/aarch64_emit.h` | `1ee79af6dd852894dd16660454ca89490cf45afe` | `GPL-2.0-or-later` |
| `include/skrillex/exoboot_handoff.h` | `ab8f6b379e6eb2904142bfaa2a75ee5c7d000cb5` | `GPL-2.0-or-later` |
| `include/skrillex/exoboot_p0_witness.h` | `5a1345260bf738a2937114829db51cf200be7d7c` | `GPL-2.0-or-later` |
| `include/skrillex/usir.h` | `e417e35f62f3cb325c542ac41c96dbbd88961de9` | `GPL-2.0-or-later` |
| `include/skrillex/x64_lift.h` | `cfcc8d9708bbca0f8b59cf0ae392457953cb770b` | `GPL-2.0-or-later` |
| `source/aarch64_emit.c` | `b0db854bda844a1e6dec353377e5dc2b7fc5a5de` | `GPL-2.0-or-later` |
| `source/exoboot_handoff.c` | `410cb45d3ef97db8959ca7c8edc8c11109d2d0d9` | `GPL-2.0-or-later` |
| `source/exoboot_p0_guest.h` | `aee962f403ef5726c9bab431b6039e70b514f2e5` | `GPL-2.0-or-later` |
| `source/exoboot_p0_witness.c` | `224803321de13561da716fedfb4b6cb06734444a` | `GPL-2.0-or-later` |
| `source/preos_memory.c` | `2b0b87f3c506a4cc17178e1d500b9bbc8df5a178` | `GPL-2.0-or-later` |
| `source/usir.c` | `d6b642f2bdbebd79b6229d1568dbb3a38369b759` | `GPL-2.0-or-later` |
| `source/x64_lift.c` | `eb01031f7d1ded82acf81c159840a314fd1527b7` | `GPL-2.0-or-later` |
| `source/x64_lift_internal.h` | `cf67bd5a575d6612ba50cf99c00cc8f2ec705bba` | `GPL-2.0-or-later` |

This list deliberately excludes compiler/system headers and is not a
combined-image source or license clearance. For the first target link,
archive the exact Exoboot and Skrillex pins, both toolchain revisions and
arguments, the target linker map and symbol/object list, generated inputs,
and compiler dependencies. Record source, notice and license provenance
for each additional object from either repository. Resolve unexplained
inputs or notices before release. Keep this inventory separate from a
repository-wide license change and from physical boot qualification.

## Matching AArch64 link input (not firmware)

[Skrillex paired-host run 48943686162](https://github.com/Garyu-tt/skrillex/actions/runs/48943686162) built `d2fd556cfb37dc9de9f990c87dc328d87746bdfc` on a native Linux ARM64 runner with Cortex-A57 compiler flags. Its artifact `16603412655` has ZIP SHA-256 `38019ad4a7264fa02fd6ed48733cdf8a0011cffdb0e92beffda90dd30c28222e`.

`skrillex-preos-p0-witness.o` from that archive has SHA-256 `107103769d7f4c999e557e95219a9785448ac87d69e431d627f7ac995578b95b`. After verifying the archive and object hash, `readelf -hW` reports little-endian ELF64 AArch64 `ET_REL` with entry address zero. `nm -u` is empty; `skr_exoboot_p0_witness_v2` is a defined global function, not an executable entry address. `readelf -Wr` lists 479 AArch64 relocations, including 148 `CALL26` and 9 `JUMP26`.

The runner reported a 704-byte static frame for that function (not whole-chain stack usage) and 4,656 bytes of guest workspace. The native return followed by fixed translated AMD64 ran with Linux-owned workspace; this route did not boot on Nintendo Switch.

Use this object as a separate AArch64 link input, not as an ARMv4T/BPMP object or a raw payload. The first target link must resolve the relocations in the final layout and record the generated veneers, if any, the final entry symbol and sections, and the total stack/workspace budget for that firmware. The final link, load addresses, exclusive board ownership and physical execution remain **NOT RUN**.

### Segment evidence for the first target link

[The #195 callable check](https://github.com/Garyu-tt/exoboot/pull/195)
uses relative offsets in a zero-based model. It checks the shape of the
CI image, not whether its fixed-address ELF can be moved. It uses file
sizes only after checking that file and memory sizes agree. Keep that
no-state check for the synthetic image.

For the separately authorized target receipt, record the linked virtual
address, the intended mapped interval, the number of file bytes copied, and
the total memory extent for each loadable segment. Tie those fields to the
exact image and target linker map. If a segment includes a zero-filled tail,
record its initialized interval separately instead of budgeting from file
bytes. These records supplement the existing ownership and recovery
evidence; they do not authorize a launch or establish a hardware result.

## Optional Arch kernel decompression witness (host only)

The direct-guest diagnostic can check the authenticated-ISO Arch kernel
fixture `7.3.6-arch1-2` without changing the Ubuntu CI default. Use
`arch/boot/x86_64/vmlinuz-linux` from the matching Arch ISO; verify the
release through Arch's normal signing process before extracting it.
The offline prefix utility checks the exact guest SHA-256, image length,
and the independent native Zstandard output before writing a reference:

```sh
python3 tools/linux-efi-zstd-prefix.py --fixture arch --mib 4 vmlinuz-linux arch-prefix.elf
```

Build `tests/exoboot_linux_efi_probe.c` with the same diagnostic Skrillex
pin and source list used by `exoboot-linux-efi-probe.yml`. Add
`-DEXO_EFI_WITNESS_BASE=0x2600000 -DEXO_EFI_WITNESS_PAGES=17408` to that
local build (the existing Ubuntu defaults remain unchanged). The numbers
identify the guest LoaderCode allocation on this exact test fixture;
they are not Switch addresses or a board RAM budget. Run the local
diagnostic with `vmlinuz-linux 60000000 arch-prefix.elf` and require
`LINUX_EFI_WITNESS match=1 bytes=4194304`. A pass shows only byte identity
of the four-MiB decompression prefix at the diagnostic checkpoint, not
GRUB, initramfs, ExitBootServices, Linux userspace, or hardware startup.

### Extended Arch checkpoint (local, opt-in)

For the same pinned Arch fixture, select the 6 MiB reference with
`python3 tools/linux-efi-zstd-prefix.py --fixture arch --mib 6 vmlinuz-linux arch-6m.elf`.
Keep the Arch LoaderCode flags above and also compile with
`-DEXO_EFI_ENABLE_ARCH_EXTENDED_WITNESS`. Run the diagnostic with
`vmlinuz-linux 72000000 arch-6m.elf` and require
`LINUX_EFI_WITNESS match=1 bytes=6291456` and a budget stop at 72,000,000
retired instructions. The additional option is disabled for the standard
Ubuntu CI build. This compares only the prefix and is not boot acceptance.

For a later checkpoint on the same exact Arch kernel, select `--mib 8` with
the same opt-in flags and run `vmlinuz-linux 120000000 arch-8m.elf`. Require
`LINUX_EFI_WITNESS match=1 bytes=8388608` and a budget stop at 120,000,000
instructions. This is a byte comparison during decompression, not an EFI
handoff or a successful Arch boot.

At the later local checkpoint, select `--mib 12` on the same exact Arch
kernel. Reuse the opt-in and guest LoaderCode flags above and run
`vmlinuz-linux 200000000 arch-12m.elf`. Require
`LINUX_EFI_WITNESS match=1 bytes=12582912` and a budget stop at 200,000,000
instructions with the same 12 EFI calls. The independent Zstandard prefix
has SHA-256 `aecf7f5353b08ad86eed4745686334608451d08f1f641bed148e9453b40c1fdd`.
This remains a host byte comparison during decompression, not GRUB,
ExitBootServices, Linux initialization, or a physical Switch run.

For the 16 MiB host checkpoint, use Skrillex integration commit
`9aa56e0427fbdef5d385c342381c569afa168abf` with the same source list and
the opt-in flags above. The standard Ubuntu EFI workflow does not enable
this Arch checkpoint, even when both builds use the same Skrillex commit.
Generate the native oracle with `--fixture arch --mib 16` and run
`vmlinuz-linux 300000000 arch-16m.elf`. Require a budget stop after
300,000,000 retired instructions with 12 EFI calls and
`LINUX_EFI_WITNESS match=1 bytes=16777216`. The native reference SHA-256 is
`8292204a259bbf63485c9c5c25c0b68414de75ae2c838a918d6c9bb4f8a59ad2`. This
compares decompressed bytes only; it does not test GRUB, EFI handoff,
Linux initialization, or physical hardware.

At the host diagnostic ceiling, use the same opt-in build and Skrillex
revision with `--fixture arch --mib 24`, then run
`vmlinuz-linux 500000000 arch-24m.elf`. Require a budget stop at
500,000,000 instructions and 12 EFI calls, plus
`LINUX_EFI_WITNESS match=1 bytes=25165824`. The independently decompressed
24 MiB prefix has SHA-256
`7e04d252c988e00d8a6b3de595c70c0daf9b4b762b2a25d1543f1d29ca24248a`.
This does not qualify the remaining decompression or execution outside the
staged PE. The probe still stops at that boundary; no boot result is implied.

### Verify a host diagnostic trace against the original image

Keep the raw log of one diagnostic execution, not an Actions transcript or a
concatenation of runs. Use the SHA-256 of the authenticated fixture, independent
of the trace. For example, given the official Arch image above:

```sh
python3 tools/linux-efi-verify-trace.py --sha256 071e7c01602601f2b04af4a60fa180b103aedbba6e2c921089390b758f33e941 vmlinuz-linux arch.log
```

This compares the retained instruction windows and final bytes with uniquely
mapped, file-backed executable PE sections. It refuses a truncated trace or a
byte mismatch instead of reporting partial success. It does not validate guest
memory, the retirement count, service semantics, or a boot.
