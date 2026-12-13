# Linux direct profile14 fixed-asset transport

This lab-only transport delivers the three immutable profile14 inputs without
accepting a path, physical address, size, digest or timeout from the host.
It is compiled only with `EXO_R228_PROFILE14_LAB=1`, requires
`EXO_AB_TRIAL_HOLD=1`, and admits mutation only while unconfirmed slot A is
running with slot B retained as confirmed.

## Wire contract

Authenticated MEAPI management opcodes are reserved as follows:

| Opcode | Operation |
| --- | --- |
| `0x214` | `ASSET_STATUS(asset_id)` |
| `0x215` | `ASSET_BEGIN(asset_id)` |
| `0x216` | `ASSET_DATA(offset, bytes...)` |
| `0x217` | `ASSET_FINISH(asset_id)` |
| `0x218` | `ASSET_ABORT()` |

Asset IDs 1, 2 and 3 select the runtime, kernel and initramfs respectively.
Their canonical and `.part` paths, exact sizes and SHA-256 digests come only
from `linux_direct14_assets.h`. Data chunks are sequential, non-empty and at
most 472 bytes. A lost mutation receipt is never retried in the same MEAPI
generation.

## Publication and recovery

`BEGIN` first reads and hashes any canonical file. An exact canonical file is
an idempotent success. A mismatched canonical file is preserved and staging is
refused. Otherwise only the fixed `.part` path is replaced.

`FINISH` requires the complete expected byte count, then performs this strict
sequence:

1. `f_sync` the `.part` handle;
2. close it;
3. read back and hash `.part`;
4. prove that the canonical path is still absent;
5. rename `.part` to the canonical path;
6. read back and hash the canonical file again;
7. checked `sd_fat_end` retirement of the retained ticket;
8. publish READY.

The phase machine rejects skipped or backward transitions. A close, rename,
post-rename verification or unmount ambiguity leaves the transport UNCERTAIN,
blocks start, and requires reboot. Disconnect, generation rollover and an
explicit abort close the owned handle and unmount; an incomplete `.part` may
remain, but a canonical name is never created before full verification.

## SD ownership and input admission

Profile14 requires `FF_SD_MOUNT_FENCE=1`. `BEGIN` acquires one persistent
`sd_fat_ticket` which remains live through every `DATA` packet and is released
only by `FINISH`, `ABORT`, disconnect or generation teardown. `STATUS` uses a
separate bounded ticket that is acquired and retired inside that command.
Every `f_open`, `f_stat`, `f_size`, `f_read`, `f_write`, `f_sync`, `f_close`,
`f_mkdir`, `f_unlink` and `f_rename` has a `sd_fat_current` observation both
before and after the operation. Offsets and phase transitions are committed
only after the post-operation observation succeeds.

`sd_fat_begin < 0`, lost current ownership, or failed `sd_fat_end` latches
UNCERTAIN. The physical ticket generation is cleared only after confirmed
retirement. There is no legacy `sd_mount`, `sd_unmount` or
`sd_unmount_checked` call in the stager.

The guarded FatFS registration rejects legacy mount, unmount, raw SD and
controller-management entry points, but intentionally does not reject a
direct `f_open` against the already registered volume. Consequently the GUI
is also an admission boundary: `BEGIN` requires debounced quiet local and
remote input; management pointer/gamepad commands are denied while non-idle;
and LVGL tasks plus physical touch, Joy-Con and remote-pointer drivers are
frozen throughout the lease or UNCERTAIN quarantine. Only the existing
explicit DRAM periodic-training and temperature/fan maintenance tasks continue
to run; they do not access SD or dispatch input. The direct two-volume button
cancellation path remains available and invokes generation cleanup.

## Memory and hashing

The fixed readback scratch addresses lie inside the RAM-disk window, so the
RAM disk is deinitialized and observed inactive before any canonical or
`.part` readback. The kernel is 17,334,784 bytes, larger than the Tegra210 SE
single-descriptor limit. The shared bounded SHA adapter therefore uses
`partial_start(0x00ffff80)` followed by `partial_end(total=0x01088200,
remainder=0x00088280)`. The limit is statically tied to `SE_LL_MAX_SIZE`.

The current-boot readiness predicate is true only after all three canonical
files were independently read and hashed, the phase is IDLE, and no file or
ticket is owned. The profile14 caller must still reload and hash all three
inputs after USB retirement and before any CCPLEX power mutation.

This path writes only the named files on the SD card. It does not access NAND,
eFuse or irreversible hardware state.
