# S30: physical stock Ubuntu kernel and native VirtIO-GPU gate

## Status of this evidence packet

**RUNNING prefix, not a completed acceptance result.** S30 was launched once on
the physical Nintendo Switch Lite at host UTC `2026-12-18T07:34:44Z`, host uptime
`32099.97`. This packet preserves the first immutable snapshot and its exact
transport. The process was still running when that snapshot was captured.

The original Ubuntu `6.8.0-151-generic` kernel has executed its early boot through
Skrillex. The production native presenter opened NVIDIA Tegra X1 OpenGL with
`cpu_upload=0 readback=0`. At snapshot 01 the last sampled progress was
420,605,157 retired instructions / 51,348 runner calls, and the kernel had reached
x86 FPU initialization. This establishes neither guest `/init` nor a bound
stock VirtIO-GPU driver, guest Mesa rendering, Plasma, or P1 completion.

The guest initramfs is the separate stock-module diagnostic fixture described
in [the parent packet](../README.md), not the full Ubuntu desktop image.
All kernel/module/library binaries remain original distribution files. There
is no guest source modification, software-renderer substitution, or new
physical GPU/Wi-Fi driver in this gate.

## Exact launch inputs

| Input | Bytes | SHA-256 or source identity |
| --- | ---: | --- |
| Skrillex source | — | `d664a40d456fafca979ea6f6ea6b8cac2b570455` |
| Native ARM64 runner | 521,496 | `73cde071b1df44047c75026a5f0f21c2a214a6b7aca2f181cb653e6886845df8` |
| Runtime add-on | 1,371,264 | `e3c75100fa16565a70d678c7ce549079e7f11719939f09d27015941861d50e00` |
| Original Ubuntu kernel | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Diagnostic stock-module initramfs | 3,896,968 | `59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550` |
| Exact launch script | 3,868 | `ee0d08b2b13eb3a1190d1cf722274bf1807f1072fd5e0abeb4d7dfea333bcf63` |
| Complete 71-file check list | 8,279 | `177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539` |
| Private original ARM64 loader | — | `de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b` |

The [qualified native runtime packet](../../p1-integrated-native-runtime-20261218/README.md)
records the complete source/build/dependency chain and preflight tests. The
snapshot includes the full runtime manifest, expected hashes, actual process
argv/maps, host boot ID, mounts, modules and memory state.

The launcher uses 1,536 MiB guest RAM, an 8-billion-instruction bound,
1,100,000-call bound and a 7,200-second host wall limit with 5-second termination
grace. It selects `--profile16 --rtc-host --native-kernel-zstd --gpu-virgl=gl
--gpu-output=720x1280:90`. The stock kernel receives standard command-line
configuration for serial output, a single CPU, PIC interrupts, fixed load base
and the diagnostic `/init`; its source is not patched. Network and input
devices are not enabled in this first physical driver gate.

The qualified native Zstd library decompresses the unchanged bzImage payload
to ELF SHA-256 `f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390`,
66,692,624 bytes, entry `0x1000090`. The initial native presenter reports
`NVIDIA Corporation / NVIDIA Tegra X1 (rev B) (nvgpu)/integrated`.

## Preservation and reproduction boundary

`launch30.sh` refuses an existing sample directory, wrong host boot ID,
insufficient available RAM, or any mismatched pinned file. The physical run
writes only `/run/p0/sample-30` on the existing RAM host. Its recorded mounts
contain no SD filesystem. Accepted S27, A-slot and SD configuration are retained.

This is a historical, exact-device launch script, not a command to rerun
blindly: the boot-ID and absent-directory checks intentionally prevent that.
Use the same original artifacts and qualified runtime in a new reviewed sample
with its own guards for a later attempt. Do not restart or replace an active
sample. Interactive acceptance is gated by the actual guest prompt and the
separately qualified identity-checking helper, not a timed injection.

## Immutable evidence

- Snapshot 01 was copied from regular sample files while the process ran; FIFO
  contents were not copied. Files therefore describe a running prefix, not an
  atomic final state. Host capture UTC is `2026-12-18 07:49:14`, uptime `32970.09`.
- Original snapshot archive: 65,784 bytes, SHA-256
  `33fc9b048a4b3fc5b9a4c6467d039bbbd469f4c5cbd102c2f928e4fc3b8d2ffe`.
- `prefix-evidence-01.tgz`: 189,896 bytes, SHA-256
  `c3a9dc4fa5547ef10d869dbf830425a3f8ace6ad54edc362d2b4d7c00b2202f8`.
  Contains the original snapshot, all nine export receipts, export serial,
  staging/transfer receipts and scripts, commands 9958–9967, and explicitly
  bounded raw serial ranges. No serial port was reopened to collect it.
- `snapshot-01/` is the readable exact extraction of the original snapshot.
  `prefix-evidence-01/` is the verified transport packet extraction.
- The transport packet's original manifest had a literal `\\n` after its JSON
  value. That suffix is preserved in the immutable archive and
  `MANIFEST.literal-newline.raw`. The readable `MANIFEST.json` normalizes that trailing separator and Windows
  path separators; each changed path retains its original archive member name.
  Extracted paths use portable forward slashes. All 35 declared member sizes
  and SHA-256 values were checked independently after download.

Host UTC, laptop capture UTC and guest kernel timestamps are different clock
domains. Instruction progress is sampled; the snapshot's last progress line
is not an exact termination count, a boot-time result, or a frame-rate measure.
The early long BLAKE2s interval subsequently progressed to SLUB/KPTI and other
initialization. No hang or performance improvement is inferred from that
interval alone. A later final packet must preserve the actual completion
boundary and outcome before this gate can be accepted.
