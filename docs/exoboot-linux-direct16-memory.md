# Linux Direct 16 memory preflight

The ABI2 decoder in Skrillex checks the mailbox and its two CRCs. The checks in
`exoboot/core/linux_direct16_ownership.h` apply a separate, stricter policy to
the decoded reservations. A valid mailbox alone gives no right to use memory.

The initial policy covers the no-storage-service configuration only. Each
of the runtime, Fixed128 arena, complete kernel and initramfs reservations,
and every guest bank needs its own exclusive interval. The caller must bind
these to the same generation and digest, report other live intervals, and
establish that the chainloader is inactive. Supplying a copy of the requested
layout as proof of ownership is invalid. The checker compares digests. It
does not compute a lease digest or authenticate an owner.

`bootloader/skrillex_linux_direct16_platform.h` reads the existing Profile13
BDK predicates for the RAM disk, SD, eMMC and USB storage/DMA state. It never
requests a teardown. The aggregate observation replaces any caller-provided
storage-idle bit. This is an observation at a point in time. The memory owner
must also keep those resources idle for the duration of the lease.

## Capacity of the current Nyx windows

| Accounting step | MiB remaining |
| --- | ---: |
| RAM disk and alternate SD DMA buffer, assuming exclusive use | 1408 |
| Exclude PSTORE, BIS cache and BIS lookup, rounded out to 2 MiB blocks | 1020 |
| Exclude runtime (2), native arena (8), kernel (32) and initramfs (2) | 976 |
| Minimum guest RAM in ABI2 | 1536 |

The 976 MiB value is an upper bound before considering additional active
users. No arrangement of banks in these windows can meet the minimum.
The three 512 MiB banks used by QEMU virt each violate the policy. No
high-memory range has been granted by the board. The separate LD16 table builder in Skrillex
can represent high guest banks offline. Its virt-only runtime still admits
just the low test ranges. The Nyx ownership check rejects high banks.

The Nyx launch path remains unchanged. A board launcher still needs an
independent owner for sufficient physical RAM, a compatible A57 mapping,
asset identity checks, a matching ABI2 receiver and a qualified recovery path.
Do not deploy the virt runtime to a Switch.

## Reservation inventory

The existing MEAPI Admin `telemetry-snapshot` command exposes the same
complete sample as the KVM client. The v4 sample contains configured DRAM
and VPR sizes. Zero throughput in one sample cannot prove DMA quiescence.

A separate Nyx diagnostic build enables a single authenticated, read-only
`ld16-reservations` request (local opcode `0x226`, no arguments). Build in
empty output directories with devkitARM.

```sh
make -C nyx EXO_AB_TRIAL_HOLD=1 EXO_LD16_INVENTORY=1 EXOBOOT_LINK_MAPS=1 \
  BUILDDIR=../build/ld16-inventory/objects OUTPUTDIR=../build/ld16-inventory/out
```

The normal image excludes the handler. The diagnostic image leaves the
confirmed slot selected for recovery. No autonomous reset has been
qualified. An operator must verify the actual running trial, confirmed slot,
hashes and recovery before any attended hardware experiment. No LD16
asset transfer, power-up or START operation is added here.

The device reads the same fixed geometry fields twice. Mismatches,
unsupported chip or density, and invalid intervals prevent publication.
The v1 response contains 38 little-endian words (152 bytes). Its header
holds version 1, chip major 2, device time in ms, DRAM MiB, count 8 and
flags 0. The remaining eight pairs of 64-bit bounds give half-open intervals
in VPR, SEC, MTS, GEN1 through GEN5 order. The interval [0,0) means the
sampled size was zero. Masked reads could also give stable zeros. The
client cannot select register addresses or infer free space. Preserve
other owners and DMA exclusions independently.

The optional `ld16-reservations --observation` sends the same opcode with
one additional little-endian word (2). Require an explicit v2 response.
The first 152 bytes have the v1 layout with version 2. Two little-endian
words follow, bringing the total to 160 bytes.

* `base_nonzero_mask` uses bits 0 through 7 in interval order. A set bit
  reports a nonzero low or high base word even when the size was zero.
  The interval still reads [0,0) for a disabled range. A clear bit cannot
  distinguish a zero register from a masked read.
* `busy_mask` uses bits 0 through 4 for an active RAM disk, SD still in
  use, eMMC still in use, active UMS, and USB DMA still in use. The same
  BDK checks used by the platform run before and after the two geometry
  samples. A change or any unknown bit prevents publication.

A live MEAPI session itself uses USB DMA. This query never shuts down
drivers. A busy result can veto handoff. Even a zero mask cannot certify
continuous ownership or authorize launch. Verify device retirement on the
board after closing the transport and before handing control to the A57.

### Previous USB release

The optional authenticated `ld16-release` request (0x226, 3) reads the
immediately preceding passive USB acquisition in the same Nyx boot. It
never initiates a disconnect. The recorder runs after the existing
controller teardown, positive hardware readback and software release.
Only a previously RUNNING passive session qualifies. The session counter
counts passive acquisitions, not MEAPI HELLOs. Initial idle, skipped
acquisitions, counter exhaustion, failed retirement and inconsistent
samples cannot produce a valid reply.

The 36-byte response has nine little-endian words. They carry version 3,
chip 2, current and released session IDs, release time in device ms, two
busy masks in v2 order, then two flags words (bits 0–2 mean owner NONE,
phase IDLE and chainloader inactive). Both pairs are sampled after USB
retirement. The report is historical and grants no access to memory.
SD can still be mounted when USB has retired.

### Board preflight

`exoboot/remote/linux_direct16_preflight.h` compares full ABI2 reservations
against DRAM limits, the MC exclusions and an independent live owner list.
Geometry alone can describe upper banks. The board adapter rechecks the
Profile14 live USB and chainloader gate, then the Profile13 storage
predicates and original LD16 ownership policy. The latter still prohibits
unverified high banks. The release report cannot serve as an owner receipt.
The SD handoff and the board preflight also reject any shared USB PHY
reservation or quarantine. Both can coexist with an idle gadget and no
gadget owner. Only the live checks cover this separate software exclusion.
The historical USB release flags retain their original meaning.

### Retiring the asset reader's SD session

An SD busy bit is compatible with an unmounted card and a live controller.
For example, the slot status reader can mount and unmount SD without
stopping the controller. Do not infer outstanding writes from this bit.

`bootloader/skrillex_linux_direct16_sd.h` provides a synchronous handoff
for an asset reader that already holds its own `sd_fat_begin` ticket.
Keep the GUI, USB discovery and A/B polling outside this window. Close
all files and directories first. The adapter checks the Profile14 USB and
chainloader predicates, leaves eMMC and RAM disks alone, retires the
guarded FAT session and checks for a vacant volume before stopping SD.
The final readback includes the Profile13 platform checks. A busy result
retains the ticket. On uncertainty the same stage remains quarantined.
There is no automatic retry, remount, startup action or USB command for
this operation. It is not invoked by the inventory image.

`sh tools/check_sd_mount.sh` exercises the production FAT and SD code on
a memory-backed controller. Modes 4–8 cover success, failed sync, failed
controller shutdown, a stuck clock and a stale ticket. Hardware retirement
and upper RAM ownership must still be verified separately.

## ABI2 input page

`exoboot/remote/linux_direct16.h` serializes a validated no-storage plan
into a fresh scratch page. It never dereferences the addresses in the
plan. Success establishes wire validity only. For the independent
interoperability test, pipe `exoboot_linux_direct16 --emit` to the
Skrillex `ld16-abi-map --compare` test process. The synthetic 1.5 GiB
bank starting at 4 GiB must still fail the Nyx ownership check.

## Completion and storage tests

`exoboot/remote/linux_direct16_completion.h` consumes a stable, private
4096-byte snapshot. The caller retains the original plan and the expected
TTBR0 from the linked runtime. It checks the exact input and report,
projected memory ranges, A57 register state, guard, stack, STOP, terminal
HLT and the complete serial ring CRC. Test it with the independent
Skrillex test executable by piping `ld16-completion --emit` to
`exoboot_linux_direct16_completion --check`. The vector is synthetic.
A valid halt does not establish userspace execution.

`exoboot/remote/linux_direct16_storage.h` implements synchronous sector
requests using existing `exo_block` operations. Each 64-byte frame has
16 little-endian words. Each request borrows one of two 64 KiB buffers.
The server also owns a separate private 64 KiB scratch buffer.

| Word | Request | Response |
| --- | --- | --- |
| 0 | 0x3153444c | 0x3152444c |
| 1 | Version 1 | Echo |
| 2–3 | Nonzero session generation, low word first | Echo |
| 4 | Sequence starting at 1, UINT32_MAX reserved | Echo |
| 5 | READ 1, WRITE 2, FLUSH 3 | Echo |
| 6–7 | RAW 0 or ISO 1, then sequence modulo 2 | Echo |
| 8–9 | LBA, low word first | Echo |
| 10–11 | Sector count, bytes per sector (512 RAW, 2048 ISO) | Echo |
| 12 | CRC32C of WRITE payload, otherwise zero | CRC32C of successful READ payload, otherwise zero |
| 13 | Zero | Success 0 or backend failure 1 |
| 14 | Zero | Request CRC32C |
| 15 | CRC32C of bytes 0 through 59 | CRC32C of response bytes 0 through 59 |

ISO is read-only. FLUSH requires writable RAW, LBA zero and count zero.
Both devices share a sequence. The server consumes it before any I/O.
Invalid frames receive no reply. A backend failure or reentry quarantines
both devices. The client treats missing or inconsistent replies as uncertain
completion and cannot replay the operation. The platform must enforce
deadlines, stable device bindings, cache visibility and exclusive ownership
until transfers have retired. Frame checksums are integrity checks only.

The test executable `tests/exoboot_linux_direct16_storage_peer.c` uses
pipes and a private temporary RAW file. It syncs, closes and reopens the
same inode read-only after FLUSH, then serves a second generation without
the ISO. With `--segmented` after the ISO path it instead attaches eight
private sparse files of 2 GiB through `exo_segments_attach`, checks both
sides of the 4 GiB offset and requires one sync of every part. The guest
reads back four sectors starting at LBA 8388607 without the ISO. No
physical FAT32 volume is involved. See the Skrillex LD16 A57 document
for the cross-project test.
The transport is host-only. Neither handler registers a Nyx launch command
or grants a lease over memory or a physical disk.

## Attended SDMMC1 retirement trial

Add `EXO_LD16_SD_TRIAL=1` to the non-confirming inventory build above.
This diagnostic requires the first running B attempt with confirmed A,
the T210B01 chip, the idle home screen and a matching journal sequence.
Verify both images and the return path before activation. An operator
must be present for a manual restart if the device stops responding.

The authenticated `ld16-sd-test SEQUENCE` request (0x227, version 1)
reserves the only attempt in this boot. Never resend a lost request.
The ACK reports acceptance only. After the response retires, Nyx shuts
down passive discovery and checks both observations of that USB release.
The sole remaining busy bit must be SD. The volume must already be
unregistered with zero dirty flags and open files. Only then can Nyx
check card readiness with CMD13, recheck ownership and call the existing
SD shutdown. SDMMC1 must read back in reset with its clock disabled.
Uncertain completion leaves discovery and normal GUI processing stopped
until manual restart. No file, A/B journal, or eMMC write is involved
in the diagnostic operation.

In the first new passive session read `ld16-sd-status` (0x228) and
`ld16-release` before any command that may reinitialize the card.
Match the original sequence and released session. The 48-byte report
contains 12 little-endian words covering version, sequence, released
session, result (1 retired or 2 refused), start and end ms, then pairs
of busy, release and SD masks before and after. Success requires
2 to 0, 7 to 7 and 0x1c1 to 0x100 respectively. The SD bits in ascending
order indicate initialization, mount, volume occupancy, guard, open
handles, dirty state, storage initialization, active clock and card
presence. A later `ab-status` provides a separate remount check.
The observation expires on further reconnect or reboot and cannot
authorize A57 launch or certify exclusive DRAM ownership.

### Attended input check

Adding `EXO_LD16_SD_INPUTS=1` to the SD trial build selects version 2.
It accepts only `ld16-sd-test SEQUENCE --verify-inputs`. The v1 request
cannot start this variant. Read `ld16-sd-status --verify-inputs` in the
next session before requesting the A/B journal.

The reader uses the two fixed names `0:/skrillex/ld16-1523-bzImage.bin`
and `0:/skrillex/ld16-1523-initramfs.gz`. Their sizes and hashes come
from the diagnostic input pair preserved with Skrillex #1523. This is
an independent file identity check. Neither file is executed. The
reader acquires a fresh FatFs ticket after USB retirement. FatFs writes
are refused for the duration of the scan, including checked unmount.
Each file is hashed synchronously using the Profile14 SE provider and
a single 64 KiB Nyx buffer. SD operations and SE use are serialized.

The input build also enables `EXO_LD16_RAM_GUARD`. Its per-boot ticket
blocks re-entry through `ram_disk_init` before the driver changes disk
metadata. The reader takes the ticket before entering the read-only SD
transaction and checks it alongside the FAT generation. A clean stop
releases it after SD retirement. A failure to enter the SD transaction
returns only the new ticket. Once I/O starts, uncertainty quarantines
the reader without freeing any ticket. A stale ticket cannot release a
newer one. The driver refuses to wrap the generation.

This check covers serialized BPMP calls to the RAM disk driver only.
It cannot reserve memory against another user, DMA, or the chainloader.
It is absent from the original v2 image at ea974126. The unchanged v2
wire report makes no claim about the ticket or exclusive DRAM access.

The v2 report appends two 40-byte records to the original fields.
Each contains a little-endian result and byte count, then the SHA-256
bytes. Result 0 means no scan, 1 verified, 2 missing, 3 size mismatch,
and 4 digest mismatch. An SD retirement may succeed even when one or
both files differ. Require both exact matches separately. Staging into
owned memory for launch will require fresh verification of those bytes.

With the two input paths available, run `sh tools/check_sd_mount.sh
"$kernel" "$initrd"` on Linux with OpenSSL development headers. The
test uses real FatFs on a RAM-backed FAT32 volume, the actual RAM disk
driver, the host SHA provider, and the same receipt encoder. It tries a
conflicting initialization at each hash call and replaces a ticket in a
separate fault case. The original zero-argument checks need
neither private inputs nor OpenSSL.

## Observing the guarded read and retirement

With `EXO_LD16_WINDOW=1` on the non-confirming input build, the same
serialized read records one sample before opening FAT and one after
SD retirement. Both require the same active RAM disk ticket, the
read-only fence and two matching MC geometry reads. Inconsistent
observations suppress the window report without changing storage cleanup.
Only a successfully retired and verified input pair permits readout.

In the first reconnected session use `ld16-window` alongside the v2
status and `ld16-release`. This authenticated status request uses
`0x228,3` with no address, length, or action argument. The 80 bytes
hold 20 little-endian words. Version 3, trial sequence, released session
and DRAM MiB precede two records of eight words each.

* Busy and flags reuse the storage and USB observations above.
* Heap span in bytes comes from Nyx heap telemetry and includes free nodes.
* SMMU pages and local enable are the BDK allocation cursor since the
  last reset and the software flag. They do not establish hardware state.
* SE write pending observes just the SE bit of the AHB write queue.
  An empty queue cannot rule out reads or other DMA clients.
* RAM guard held refers to the same driver ticket at both sample points.
* The overlap mask uses the MC interval order above. Bits denote
  intersections with the hypothetical 1536 MiB interval starting at
  4 GiB. Only arithmetic is performed on these endpoints.

The report cannot authorize guest execution, even with no observed
intersection. It has no control over allocations after the reader exits.
No high-bank data, page tables or client configuration are accessed.

Before submitting a test, `ld16-sd-ready` reads status selector 4 on
the same build. The eight words are version, trial sequence, passive
session, flags, SD state, busy mask, controller readiness and unused
probe. Flags 0 through 7 report the running mux, passive owner, running
session, installed UI callback, eligible UI, power, idle input and idle
admin path. A zero trial sequence is ineligible. No slot, FAT operation
or action is reserved by this query. An observation can become stale.
The existing command checks its own prerequisites on every request.

If the UI bit is clear, `ld16-ui-status` reads selector 5 without
polling a controller, sending input or reserving a test. The six words
are version 5, sequence, session, passed checks, last observed physical
activity classes and age since the local input timestamp in ms. Passed
bits 0..7 represent display ready, passive enabled, mux enabled, no
quarantine, Home, power allowed, no current touch and age at least
250 ms. Activity bits 0..4 represent buttons, pad/wired metadata,
left or right stick outside the neutral range, and touch as seen at
the last Joy-Con poll. They contain no key codes or coordinates. The
touch sample can differ from the current UI state. This observation
does not change either input arbitration or the admission policy.

On a Switch Lite (HOAG), `ld16-sio-status` reads selector 6 on the
first held B trial only. The eight words are version 6, sequence,
session, parsed SIO STATUS count, age in milliseconds, the 24 button
bits from the latest consumed STATUS, the same bits after HOME GPIO
substitution, and flags. Flags 0..3 mean SIO mode, connection, sampled
HOME asserted and current button cache matching that STATUS. The count
saturates at UINT32_MAX. Other ACKs and GUI polling never advance it.
This is a snapshot of what the input driver consumed, not an independent
integrity check on the packet. The handler performs no UART or GPIO
operation and keeps no event history. It grants no access to storage.

## Post-retirement driver hold

Add `EXO_LD16_HOLD=1` to a held window build. After the two input
digests match and the SD controller stops, the reader pins its current
RAM-disk ticket. During that interval the serialized BPMP paths for
USB acquisition, foreground USB requests, shared PHY reservation, SD
mount/init and FAT entry, eMMC initialization and SDMMC init/command
submission refuse re-entry before changing driver state. The read-only
fence and the original RAM-disk ticket cannot be released while pinned.
Loss of ownership or a failed final idle check quarantines the reader.
An invalid auxiliary observation, including a short interval or a torn
MC sample, withholds the report. Ordinary cleanup still requires a
successful independent final idle check.

The diagnostic takes 64 samples separated by at least 1000 us, within
500000 us. Each requires an idle Profile13 storage observation and
Profile14 USB/chainloader gates, matching geometry, the same guard,
zero busy mask and flags 7. Only the immediately following passive
session can read the historical result using `ld16-hold`, selector 7.
The 12 words are version, sequence, released session, count, first and
last microsecond timestamps (unsigned wrap), flags, busy, high overlap
mask, SE write pending, local SMMU enabled and maximum BDK pages. Masks
and single-bit conflicts are ORed. The fixed interval never maps, reads
or writes guest backing. No arbitrary interval is accepted over USB.

The driver hold only covers the named cooperative entry points. It
cannot establish the state of every DMA client, make a reservation in
an independent DRAM allocator or authorize a guest. The hold ends
before USB returns. Never reuse this receipt to start the A57.

## Targeted checks

Run in a temporary directory for the output binaries. The tests also run
in the existing R228 ownership workflow.

```sh
d=$(mktemp -d)
for t in exoboot_linux_direct16 exoboot_linux_direct16_reservations \
         exoboot_linux_direct16_completion exoboot_linux_direct16_storage \
         exoboot_linux_direct16_inventory exoboot_linux_direct16_ownership \
         exoboot_linux_direct16_release exoboot_linux_direct16_preflight \
         exoboot_linux_direct16_sd_trial skrillex_r228_profile13_platform_ownership
do
    cc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -Ibdk "tests/$t.c" -o "$d/$t"
    "$d/$t"
done
```

The tests enumerate aligned blocks, exercise missing or inconsistent receipts,
and verify that simulated busy peripherals veto the plan without any storage
teardown. None of these tests accesses physical DRAM or starts a guest.

## LD16 retained input check on a held trial

Add `EXO_LD16_RETAIN=1` to the hold build. The serialized reader validates
the Nyx heap chain before allocating a single block and leaves 1 MiB free
at the end of the heap. It copies each verified-length chunk of the two
fixed files while streaming. No second file read is needed. Allocation
refusal leaves the ordinary streaming test available.

After SD retirement and the 64th observation, while the same driver pin is
held, the Profile14 synchronous SE hash provider rechecks both copies. This
uses the SE after the measured interval. A provider failure quarantines
the pin and allocation. A digest mismatch with clean completion suppresses
the receipt. The normal path frees the original allocation before USB returns.

Authenticated `ld16-retained` (selector 8) returns seven little-endian words
and two binary SHA-256 digests. The words are version, trial sequence,
released session, sample count, elapsed sample time in microseconds and the
two exact file lengths. The 92-byte receipt binds to the v2 and v7 records
and expires with the session. It confirms content at recheck time only.
The buffers cannot serve as a live A57 handoff or a DMA exclusion grant.

Use `sh tools/check_sd_mount.sh KERNEL INITRAMFS` for the positive case,
the two last-byte corruptions, allocation denial and provider failure.
The separate 32-bit heap fixture is documented in tests/exoboot_ld16_heap.c.

## Post-hash fence and lifetime

The separate held `EXO_LD16_FENCE=1` image requires RETAIN. It enters
`ld16_with_fence` only after the synchronous hash of both retained
files. The BDK submission path refuses new SE operations in this scope.
The driver pin cannot be dropped inside it. An uncertain completion
leaves both exclusions latched. Only serialized BPMP use is supported.

The diagnostic polls the SE state and memory interface, operation result,
errors and AHB write queue around each of eight samples. The v9
`ld16-fence` receipt reports OR and AND of clock and reset masks for
DISP1, DISP2, HOST1X, VIC, AHBDMA, APBDMA and CPUG (bits 0 through 6)
and of rail masks for CRAIL, C0NC and CE0 (bits 0 through 2).
Clock presence does not describe DMA activity. A set rail bit vetoes
the existing checked preflight. Zero bits alone cannot admit launch.

The separate integration in exoboot/remote/linux_direct16_lifetime.h
uses the shared Profile14 CPU tail. The provider must independently
reserve every resource, validate the selected layout, keep all DMA
conflicts excluded, issue checked operations and release only its own
generation. The allocation planner starts with zero available bytes.
MC geometry or a mailbox cannot add available blocks. On loss of ownership
or uncertainty the integration retains the allocation and driver pins.
Even on timeout, a successful start requires a checked stop. The caller
checks the lease again before cache invalidation and keeps the pins and
allocation quarantined if the check fails. No snapshot or release follows
a missed invalidation. A valid terminal report only establishes the ABI2 halt.

Before accepting the plan the provider must sample live clocks and rails
and a stable CPU pair using the v12 field layout. Either CPUG enable,
any active CPU rail, a missing reset or an unreadable sample vetoes
preparation. CPU bit 5 (clock stop) is required at checked STOP only.
This earlier veto cannot replace the checked CPU owner's preflight.
The 16-bank fixture exercises lost ownership on eleven boundaries including
after CPU stop. It supplies synthetic CPU and memory operations only.

The diagnostic build has no platform grant or CPU launch callback.
For the test-only synthetic provider, compile the Skrillex
`ld16-completion` target, then run
`python3 -B tools/check_ld16_lifetime.py /path/to/ld16-completion` on
Linux. Set LD16_PEER_RUNNER for a cross-compiled test peer. The tests use
the actual RAM-disk pins and communicate by pipes. No board state or
hardware authority can be inferred from the fixture.

### Nyx entry and VIC observation

The non-confirming diagnostic adds `EXO_LD16_ORIGIN=1 EXO_LD16_HANDOFF=1`
to the fence build. Entry executes two reads of PMC power status after
computing the two image addresses, before relocation or stack setup. The
comparison still decides whether to relocate. R8/R9 carry the pair past
the relocator and memset. A marker in private BSS invalidates the pair
on exception re-entry. Version and profile bytes stay at their usual offsets.
The additional ORIGIN samples bracket Nyx resource initialization.
This is the first observation possible in the slot image. The IPL executes
earlier. A reload calls its cached copy without a hardware reset.

During the entire serialized driver pin, the BDK refuses VIC initialization,
surface setup, composition and shutdown. The post-hash fence samples the
direct idle register only with the clock on and reset released. No change
to the clock or reset is requested. `ld16-handoff` (selector 11) requires
the complete v9 record for the same first session. Its 15 little-endian
words encode version, sequence, released session, three rail masks (vector,
C entry, post-resource), clocks AND, resets OR, rails OR and AND, count,
elapsed microseconds and the readable, idle and guarded VIC masks. Bit i
refers to sample i. Missing readings are unknown. A complete receipt cannot
certify scanout, other DMA clients, a memory grant, or a CPU state change.

Use `EXTRA_CFLAGS=-DEXO_LD16_HANDOFF sh tools/check_sd_mount.sh KERNEL INITRAMFS`
for the VIC-aware FatFs fixture. The independent lifetime test checks the
table-root range before publication and requires an unsuccessful release
to retain every reservation and exclusion.

### Separate IPL trace and platform observations

The held Nyx build with `EXO_LD16_PLATFORM=1` additionally requires
`EXO_LD16_HANDOFF=1`. The existing IPL R101 has no trace producer.
The optional **offline-only** root build with `EXO_LD16_IPL_TRACE=1`
samples the three rail bits twice at IPL entry, after hw_init, before
A/B selection and just before calling Nyx. Only the first B attempt with
confirmed A can carry the record in rsdv0[192..255]. The reader checks
format, sequence, journal checksum, slot, phase pairs and integrity.
Incomplete evidence stays unknown. Nothing in this record allocates memory,
authenticates a producer or changes the launch decision.

Authenticated `ld16-platform` (selector 12, 18 little-endian words) requires
the v11 receipt from the same session. Its first six words give version,
sequence, released session, count, elapsed microseconds and vector rail mask.
Next come IPL validity, four optional IPL observations and a CPU sample at
C entry. UINT32_MAX means absent. CPU and display each provide a readability
mask, union and intersection across valid pairs during the post-hash fence.
An empty mask has no measured value even if both aggregates are zero.

* CPU bits 0..4 correspond to RST_CPU_CMPLX_SET bits 0,16,24,30,29.
  Bit 5 observes the CPU0 clock-stop bit, bit 6 observes CPUG clock enable.
  These are only some of the CCPLEX requirements.
* Display bits 0..3 indicate enabled A/B/C/D windows, 4 cursor, 5..6
  display mode, 7 active read mux, 8 pending activation and 9..12 selected
  windows. A clear bit 7 means shadow settings. The probe never changes the
  read mux or selector and cannot attest active scanout addresses.

Use the ordinary build without the optional IPL flag for slot testing.
Do not install an IPL as Nyx. Neither observer includes a launch callback.

### Nyx vector and live preflight observation

The PLATFORM build also offers authenticated `ld16-vector` (selector 13)
in the first session of a first held B trial, before the SD test. No SD
request is required. The vector samples PMC twice and pairs the five CPU0
reset fields with the ACTIVE_SLOW selector twice before relocation. The
first three words of ld16_vector_pair remain compatible with selector 11.
Save the two additional samples only after clearing the private BSS.
Missing, unstable and stale observations produce no receipt.

The 13 little-endian words are version, sequence, session, vector rails,
vector resets (bits 0..4 in v12 order), vector ACTIVE_SLOW, C-entry CPU
and ACTIVE_SLOW, live clocks, rails, CPU, ACTIVE_SLOW and power conflict.
The last word is the same early veto used by the lifetime code. A clear
veto cannot authorize launch. The CPU word at C entry and the live CPU
word use the full v12 format. ACTIVE_SLOW reports a selector bit only.
No reading here predates entry into Nyx or verifies physical CPU execution.

### Cooperative reservation of high addresses

The BPMP lifetime pins the exact pool layout while inside the existing
driver and SE fence. The reservation is private to the serialized Nyx
driver domain. It covers 768 blocks of 2 MiB in 1 to 16 non-overlapping
banks. A second reservation, a changed layout and a stale ticket fail.
The pin ends only on a clean return from the fenced callback. A CPU
start requires the Profile14 checked stop and cache retirement before a
successful return. An uncertain transition retains all acquired pins.
No new independent release entry point is provided.

During the existing driver pin, the BDK refuses SMMU changes, USB device
initialization and submission, APB/AHB DMA clock enables and changes via
the display buffer setters. Normal GUI and payload paths must remain
outside this interval. SMMU allocation and domain initialization return
NULL while pinned. No existing mappings are removed or read back. The
hold does not establish safety of ongoing scanout, inherited translations,
other processors or DMA outside these entry points.

Add EXO_LD16_BANKS=1 to the PLATFORM diagnostic for an attended B trial.
After USB/SD retirement, input rehash and before unpinning, the firmware
reserves the numeric window [4 GiB, 5.5 GiB) locally. No access to these
physical addresses occurs. Each post-hash sample checks the same pin,
attempts a duplicate claim and repeats the window observation. Selector
14 (`ld16-banks`) returns twelve little-endian words after the reservation
has been retired. They are version, sequence, released USB session, sample
count, elapsed microseconds, first 2 MiB block, block count, bank count,
held mask, duplicate refusal mask, stable observation mask and release.
Missing samples do not establish stable observations. The receipt cannot
substitute for the physical owner or for continuous DMA isolation.

For host coverage run `EXTRA_CFLAGS="-DEXO_LD16_HANDOFF -DEXO_LD16_BANKS"
sh tools/check_sd_mount.sh KERNEL INITRAMFS`. Omit those extra flags for
the separate overlapping-carveout fixture.

### Independent allocation description

L16G v1 transports an owner's description between architectures with
different pointer widths. The encoder consumes the independent allocation,
ordered layout, epoch, digest, fixed ranges, asset sizes and digests.
It has no input page argument. The receiver compares two 1024-byte
little-endian snapshots against independently held identity. This is a
codec only. CRC32C checks integrity, without establishing authority.

Pipe `exoboot_linux_direct16_lease_wire --emit-lease` to Skrillex
`ld16-completion --check-lease` on the host. That synthetic fixture uses
16 disjoint banks. The board still needs a separate verified provider to
exclude incompatible users, bind both processors and preserve the actual
resources continuously through checked retirement.
