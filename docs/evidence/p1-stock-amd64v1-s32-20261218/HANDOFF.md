# S32 launcher preparation — 2026-12-18

New script: `tools/p1/launch_stock_compressed_s32.sh`, based on Exoboot
`a772aac`. S31 is unchanged. This is a local preparation result: no hardware,
SD, network configuration or transfer was accessed by this lane.

S32 uses `/run/p0/p1-stock-amd64v1-s32-01/sample-32`, a fresh COW under that
attempt directory, and the existing immutable base at
`/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz`. The base size, SHA256,
read-only mount, exact inode/allocated-block identity, kernel, loader, legacy
dependency manifest and boot ID retain S31's pins. The expanded original-archive
initrd is pinned to 38,792,704 bytes and SHA256
`fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874`,
as provided by the root task. Its actual laptop/console file is not accessed here.

The three new runtime/manifest/SHA256SUMS pins are explicit `__PIN_S32_*__`
placeholders. `inputs_ready` rejects them. Root fills them only from the actual
qualified experimental build; prestage itself does not require the runtime.

## Memory review

The unchanged admission predicate reads `MemFree`, excludes all `CmaFree`,
requires no swap and reserves the full guest/COW capacities. Both S32 modes use
its `phase=poststage` model because the base is already resident. The caller's
requested mode is recorded separately, along with before/after base identity.
Prestage verifies the existing base and adds an 80 MiB remaining-transfer
allowance above the 128 MiB host reserve; parent and detached-child launch
admissions retain 128 MiB. No old COW storage is credited or deleted.

| Reservation | Value |
|---|---:|
| Guest RAM | 1536 MiB |
| New full COW cap, including metadata | 128 MiB |
| Compressed backend | 8 MiB |
| Startup runtime | 280 MiB / 293,601,280 bytes |
| Steady core execution state | 24 MiB / 25,165,824 bytes |
| GPU host backing shadows | 256 MiB |
| Host reserve | 128 MiB |
| Extra remaining-transfer allowance at prestage | 80 MiB |

Read-only inspection of current Skrillex sources confirms:

- `tools/linux/replay.c` frees the original kernel/initrd buffers and closes the
  decoded ELF owner before `replay_execute` starts the guest.
- `tools/linux/replay_profile16.c` rounds staging to 2 MiB and unmaps it after
  copying guest inputs. Expanded staging is 2 MiB runtime + 16 MiB kernel +
  38 MiB initrd = 56 MiB, below the inherited 128 MiB decoder allowance.
- `tools/linux/replay_kernel_zstd.c` bounds the decoder window to 128 MiB and
  releases the decoder before profile staging; the decoded ELF remains part
  of the separately counted input copies until early release.
- `tests/x64_native_fixed_cache_config.h` retains the 8 MiB executable arena.
  The new 24 MiB core value is a policy allowance, not a measured maximum for
  every library or driver allocation.
- `source/virtio_gpu.c` limits total backing shadows to 256 MiB; these shadows
  are separate from guest RAM. `tools/linux/replay_compressed_disk.c` derives
  COW data slots only after subtracting its metadata extent from the full cap.

The expanded initrd increases the copied input by 19,135,211 bytes. Relative
to the previous startup reservation, 280 MiB includes that increase, the extra
8 MiB core allowance and 13,603,432 bytes of further margin. Startup and steady
runtime-plus-shadow allowances are both 280 MiB. This predicate remains a
necessary capacity check, not a proof of NVIDIA allocation success.

`offline-memory.json` reconstructs only the root-reported snapshot:
MemFree 2,753,032 KiB, CmaFree 515,072 KiB, no swap, old COW allocation 200 KiB.
That old allocation is already reflected in MemFree. The base's allocated
extent is 1,332,632 blocks × 512 = 682,307,584 bytes, equal to its page-rounded
size, so no additional base allocation is charged.

| Offline scenario | Required additional bytes | Remaining bytes | Remaining MiB |
|---|---:|---:|---:|
| Prestage, reserve 208 MiB | 2,264,924,160 | 26,746,880 | 25.5078125 |
| Poststage, reserve 128 MiB | 2,181,038,080 | 110,632,960 | 105.5078125 |

The expanded initrd consumes 38,792,704 bytes of the 83,886,080-byte staging
envelope, leaving 45,093,376 bytes for all other simultaneously resident new
archives, extracted files and metadata. Root must measure the actual package
before transfer. Every real decision uses a fresh live gate; the offline result
does not assert current console admission.

## Validation and integration

`sh -n`, `bash -n` and the read-only `plan` mode pass. `plan.txt` retains the
complete argument list; the COW limit, tmpfs mount size, mount block count and
recorded limits all agree on 128 MiB (32,768 host pages). The existing admission
source SHA matches its unchanged launcher pin. Parent identity checks, sealed
detached supervisor, atomic once-only sample/COW guards, runner identity,
bounded memory observer and raw completion status are retained.

Root reviews and transfers the launcher/gate, runs live prestage, then stages
the measured remaining inputs. Runtime hashes are filled before launch. The
script itself performs no transfer and changes no host USB/network settings.
No desktop or successful guest boot is claimed by this preparation.

## Observed input devices

Read-only physical command0057 showed touchscreen at event3 and Nintendo
Switch Lite Gamepad at event6. The actual S32 launch candidate passes both
through the existing native evdev/VirtIO-input implementation, with explicit
sysfs name and character-device checks before launch. This is connection
preparation, not evidence that KDE input has worked. The earlier unpinned
prestage launcher remains preserved unchanged on the console.

## Frozen runtime candidate

The full ARM64 runtime completed with72 recorded build/unit actions. Source
9ace70f9b95ead2a92737a22553479ff3855102e, tree489fbd9debc4ce680751f55ba5e2df3a1c1bd89a.
Actual receipt and exact runtime/manifest/sums pins are committed alongside.
The profile is explicitly experimental-amd64-v1, release qualification false.

Measured archive6553039 bytes plus24 extracted regular files8682952 bytes
(including source.bundle5335579) totals15235991 bytes. Expanded initrd38792704
plus these files totals54028695 bytes, below83886080-byte staging allowance
by29857385 bytes before small launcher/receipt/metadata additions. The final
live memory gate remains mandatory; no current guest-boot result is implied.
