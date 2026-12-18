# P1 continuation — Proshka, 18 December 2026

The active target is unchanged x86-64 Linux reaching KDE on the physical
Nintendo Switch, then verified graphics acceleration. Preserve original kernel
and distribution packages. Hardware adaptation belongs in Skrillex, Exoboot
and their native backends. Continue Windows/other guest compatibility under
the same rule. The accepted `/init` and shell results are milestones.

## Latest checkpoint: three completed bounded guest runs

**Physical S31 reached the original `/init`, then the guest panicked because
stock libc rejected the CPU ISA level.** The unchanged f393/v3 runner was
subsequently stopped with an identity-checked SIGTERM. Device end time is
17:27:07 UTC (19:27:07 Kyiv), and the supervisor recorded raw status 143. The
[final physical packet](evidence/p1-stock-compressed-s31-20261218/final-01/README.md)
keeps that host termination separate from the earlier guest fatal result.
The final process snapshot lacks runner 14550, supervisor 14097 and memory
observer 14557. The last periodic record is 3,228,682,856 instructions /
396,954 calls; there is no final=1 runtime record and no exact panic retirement
count. The only presenter frame is resource-zero cleanup. KDE, guest
rendering and guest acceleration remain unaccepted.

The final 93,304-byte serial prefix preserves the complete 38,172-byte start
prefix and all 18 new sent-once commands, numbered 27 through 44. Earlier
[progress-01](evidence/p1-stock-compressed-s31-20261218/progress-01/) and
[progress-02](evidence/p1-stock-compressed-s31-20261218/progress-02/) remain
historical observations of the same runner, ordinary 3-GiB virtio-block disk
registration and original initrd release. They are superseded only for the
run's final state, not rewritten. Inspect newer receipts before using the
sole `serial-11-ncm-wsl` capture; only the coordinator owns physical transport.

The original gzip-initrd hosted f393 run reached **Run /init as init process**
at guest timestamp 299.168508. Stock libc then printed `CPU ISA level is lower
than required`; init exited with status 127 and the kernel panicked. The
coordinator independently read the 28,077-byte UART log, SHA256
`52faa8e69c99b159263b807733e75eacee5399ed24679d6d9b921259acc2c478`.
Both kernel and user-PTI W+X walks completed PASS before /init; their earlier
soft-lockup warnings did not represent an infinite checkwx loop in this run.
This is a guest fatal result, not an unsupported-instruction trap or desktop
success. Its separately sealed host termination was an external SIGTERM at
16:52:34 UTC (18:52:34 Kyiv), raw status -15; the hosted result SHA256 is
`46d6396339a25750b74a8d40214cf1152e37bc981bff85db4330eefddc118c1c`.
The next blocker is the exact guest ISA requirement versus the implemented
and advertised virtual CPU contract. Preserve the guest's original check.

A separate hosted run started **16:40:54 UTC / 18:40:54 Kyiv** in
`/srv/mirbi/memory/projects/p1-proshka-20261218/stock-desktop-expanded-01`.
Its source/binary remain f393 and
`189588fae7a70306c105f5ec7202c60f575c502c223721259de92b939c9bab85`.
The plan is `ed369fbe699e61a3622130560ca3afe0b68cffe63ec4146d13f4ff7d878fc007`;
supervisor PID 1510072/starttime 180587873, runner PID 1514449/starttime
180591574. It has a fresh mutable disk and the usual 8e9 instruction / 1.1m
call / 7200-second bounds. This run ended naturally at **17:09:29 UTC /
19:09:29 Kyiv**, exit 3, with 1,258,106,569 instructions / 157,377 calls.
Its executable fingerprint identifies original `ld-linux` bytes
`66 0f da 40 50`, PMINUB xmm0,[rax+0x50], at file/VA offset `0x28c05`.
Frozen f393 did not implement that instruction. No `/init` marker or guest
frame was recorded in this separate run. The complete fingerprint and
qualification are in the [Skrillex #1704 hosted packets](https://github.com/Garyu-tt/skrillex/pull/1704),
including `p1-stock-expanded-pminub-20261218`; later CPU fixes do not alter
either frozen run's original result.

[Skrillex #1707](https://github.com/Garyu-tt/skrillex/pull/1707) prepares its
38,792,704-byte initrd, SHA256
`fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874`, by expanding
gzip on the host. Both CPIO archives are preserved byte-for-byte, including
metadata/order/trailers. The source initrd remains unchanged. Independent GNU
gzip equality, 31 local packaging controls and packaging/factory CI pass. A
reviewed FIFO-open defect was reproduced and corrected. The derived buffer is
a standard Linux loader input, not a guest package/kernel modification; a new
physical memory gate is required before using its larger file/staging sizes.

[Exoboot #291](https://github.com/Garyu-tt/exoboot/pull/291) now contains the
fully qualified v4 presenter runtime: 69 command gates, 165 raw records and
independent exact-source/qualification review. Its binary SHA256 is
`c8ecd6e95fe585739d89d53c323d72c1d34e430887064899f9a119706c5d29af`;
addon SHA256 is
`669e55ad6aa478813fd8f5a193d55989389d4e302444750b97d144f5096cdb46`.
The new counters distinguish resource, cursor and clear presentations.
It has not replaced the physical v3. A separate opt-in cache diagnostic branch
has passed direct/2way and on/off ARM controls; its publication and subsequent
controlled pilots belong to their own evidence packets.

The historical recovery and frozen source records below remain valid. Read the
[current queue](P1-TASK-QUEUE.md) and live process identities before continuing.

## Recovered development state

Exoboot PR #287, commit `383b570d87ad35225b56b9809fd72fb9a4130d69`, was the
published starting point. Local `14dd04e` preserves 289 additional files from
the previous snapshot, including the complete native-v2 build recipe and
receipts, qualified sparse-copy tools, native network timing evidence and the
original hosted desktop preparation. Raw evidence bytes and hashes were kept.
The old checkouts and other agents' build directories were not overwritten.

The final ConfigFS NCM guard is incorporated as local `541d1e1`, from
[PR #289](https://github.com/Garyu-tt/exoboot/pull/289), remote commit
`c703e038a13bc08d3b1ed602b028b7635163dc88`, exact source tree
`aaa4c92022653512ea9846e7fce0d7e29572671f`. It retains the original bounded
rollback controls, corrects attribute/link lifetime assumptions exposed on the
real ConfigFS filesystem, and adds a separately sealed recovery for the failed
legacy attempt. The physical recovery and subsequent fresh NCM retention are
now independently checked from saved evidence. The read-only memory admission
tool is incorporated as local `ca1a382`; it has 26 offline controls, with target
BusyBox prestage now recorded separately below. Exoboot continuation
[PR #290](https://github.com/Garyu-tt/exoboot/pull/290) publishes the complete
preceding packet as `aa8fd8d1f97f6427dee7ccda79ad61b28df6982b`, exact local
`4c99fd21ca356a40485fff0207adf904e5f227c1`, tree
`f8e76e4a988da76b15e0e282b9cb046ab02d951a`. Later staging/launcher work is a
separate revision; it is not retroactively included in that frozen packet.

Skrillex continuation is [PR #1704](https://github.com/Garyu-tt/skrillex/pull/1704).
The recovered native v2, connected software frame receiver, latest input work,
SHUFPD compatibility, cache prefix revalidation, opt-in executable fingerprint,
verified compressed block base/COW, early input-buffer release and disabled-CET
RDSSPD/Q compatibility are integrated. Published head
`6dba7266aadb782a97ff2f71030f100a8fd7b156` matches local
`f393c2468a791dbaf3c8d740eebcc2539623e246`, tree
`a3a37993b2203f63f440b75341591e6fed73adf5`.

The preceding complete ARM64 runtime freezes
source `0b1b649646da9191bdf2c2de7f8fe2d292a6abc6`; the later published change
records the completed hosted result. Its
[build/qualification packet](evidence/p1-integrated-native-runtime-compressed-proshka-20261218/)
pins the 523,488-byte binary to SHA256
`aaea0e278d9a0051f34393722477a5fe429474f16373927cddeb060a650786c7`
and the 4,374,137-byte complete addon to
`04701500a199ebd7a7f7ff798f54b968b1b6bde1bc69fc87b1905cda5d19e465`.
All 196 exported text-record hashes and the runtime manifest hash were checked
locally. That preceding package remains preserved.

The updated `f393c246...` full native build completed separately at
15:38:50.695 UTC, exit 0 after 202.829 seconds. Its
[v3 build packet](evidence/p1-integrated-native-runtime-rdssp-proshka-20261218/)
preserves 156 exact records and 69 command output pairs, all checked by the
coordinator. The new 523,488-byte executable has SHA256
`1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9`;
its 4,423,652-byte addon has SHA256
`c920d716bbc41fbc16ab30a0f3e76a622e5919f0458fe07ab533475d504b70ae`.
The cloned source is clean and its v2 donor unchanged. This qualifies the
build/components; the later physical mini-preflight is recorded separately
below. GitHub API commits have different metadata from local commits; exact
tree equality establishes publication identity.

## Physical S30 final result

The complete archive is now in
[physical-s30/final-01](evidence/p1-stock-gpu-20261218/physical-s30/final-01/).
Archive SHA256:
`f55ac429588c485363f8f7bbcf5d065e2e95f13f0ff7cfc40755b579ba8765b2`.
The serial export was assembled and SHA-verified before extracting regular
evidence files. The FIFO was not restored as a live endpoint.

S30 used the original Ubuntu kernel with a diagnostic driver-only initramfs,
source `d664a40d456fafca979ea6f6ea6b8cac2b570455`, runtime SHA256
`73cde071b1df44047c75026a5f0f21c2a214a6b7aca2f181cb653e6886845df8`.
The original guest `virtio_gpu` driver loaded, advertised one scanout and two
capability sets, and created `virtio_gpudrmfb`. Its nonce-bearing output states
`driver-load-only guest-rendering-and-presentation-unqualified`. The final
launcher raw status is 143 from the outer deadline. Last printed retirement
is 3,384,469,955; it is not an exact final instruction count.

The original host remains boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. S30 launcher/runner have exited. A final
read-only process inventory confirmed no guest runner. The remaining native
network process is the previously prepared wpa_supplicant with an empty
configuration, not a guest or an authenticated Wi-Fi link.

## First complete hosted Ubuntu result

The recovered final record is in
[first-run-final-01](evidence/p1-stock-ubuntu-hosted-20261218/first-run-final-01/).
The original full rootfs attempt ended at 09:12:36 UTC, exit 3, after
1,877,687,104 retired guest instructions. The stop is unsupported opcode `66`,
RIP `0x748ed995c2d0`. The disk is unchanged from its original hash; no systemd,
login, desktop or guest rendering result was accepted.

The original ld.so contains SHUFPD at the corresponding page offset. The exact
29-instruction original loader fragment now passes on host and AArch64, with
independent native-x86 comparison and fault controls. Original full-run byte
redaction prevents claiming proven live attribution.

The subsequent full original-image run, frozen at `5f00a9f...`, also finished:
14:57:12 UTC (16:57:12 Kyiv), natural exit 3 after 1,876,976,031 retired
instructions and 2,370.946 seconds. Its unsupported opcode is `f3` at
`0x76d1dcaf0053`. The connected software scanout received zero GPU commands,
fences and frames; the serial log ends at initrd-memory release. Original and
writable rootfs copies both retain the original digest. This is a new observed
stop, not proof of SHUFPD's live attribution or a KDE milestone. The frozen
runner predates executable fingerprints, so the exact live F3 instruction
was not attributed by that run. See the
[complete hosted result](https://github.com/Garyu-tt/skrillex/blob/ca50e42cce43be5c353cd2c5b7d26c8f42e0abfc/docs/evidence/p1-stock-software-capture-20261218/README.md).
Do not relaunch the completed directory
`/srv/mirbi/memory/projects/p1-proshka-20261218/stock-desktop-capture-01`.

A fresh fingerprint-enabled run of source `669e879...` then stopped naturally
at 15:44:57 UTC, exit 3 after 1,862,758,333 instructions and 2,395.413 seconds,
RIP `0x79336cf8b053`. Its complete 15-byte executable fingerprint is
`6b142b614537986bd4f20fe9315d35d817164d36a554d806c9cfb9cd31d4b358`.
The exact hash matches original initrd `ld-linux-x86-64.so.2` at offset
`0x26053`, beginning with `RDSSPQ RAX`. This is the unique match among 2,241
candidate executable windows in 45 original initrd ELF files at the matching
page offset. The inferred load bias is page-aligned. This establishes the
stopped-window attribution within that scanned scope; process mapping and
whole-rootfs uniqueness were not independently inspected. Source and mutable
rootfs digests remain the original value, with zero GPU commands and frames.
The [compact result and attribution](evidence/p1-stock-ubuntu-hosted-20261218/fingerprint-final-01/)
preserve the exact receipts; full raw evidence remains in Skrillex.

The stock worker started a fresh hosted run of the qualified RDSSP source
`f393c246...` at 15:47:02 UTC, using fresh writable state and the same original
guest inputs. It is an in-progress observation, not an accepted boot result.

## Physical transport: failures, recovery and accepted workaround

The original NCM helper was staged by exact hash in RAM. Its first start refused
before ConfigFS mutation: all 19 observed attribute files had new inode
numbers despite unchanged type, path, device and bytes. All nine directories
and the literal ACM symlink retained their identities. The seal passed all ten
entries and the original ACM binding remained functional. This is a real
ConfigFS attribute-lifetime behavior missed by ordinary filesystem fixtures.

After that correction, the native NCM function enumerated but the old helper
incorrectly rejected ConfigFS's normalized relative link. The original failed
attempt and seal remain in [the initial packet](evidence/p1-native-ncm-physical-20261218/).
Final helper SHA256
`62e59a14422efbbd8363968dfca4a9091d60121976359ebe5bbf4a78be56898b`
verified the original seal, absent worker/guest, unchanged original gadget and
exact owned function/link, then restored ACM-only and released the owned lock.
A fresh native NCM attempt then passed a real `/dev/ttyGS0` challenge and the
Windows composite-parent receipt. The complete
[recovery/retention packet](evidence/p1-native-ncm-physical-20261218/recovery-retention-01/)
is 59,283 bytes, SHA256
`c55751e20d4328b0555efb19f3640ebf3e27c4fc0f64cf03d2dfdae00d4a87ab`;
independent checks cover 34 original/recovery seal entries and exact inventories.

Enumeration did not establish the Windows UsbNcm data path. With direct
172.31.0.1/24 to Switch usb0 172.31.0.2/24, the native host received no packets
and logged repeated `Wrong NDP SIGN`; ARP/ping failed. The unchanged native
kernel is 4.9.140-l4t. The symptoms are consistent with the historical
[upstream NCM signature initialization/format fix](https://lkml.iu.edu/1904.2/00652.html),
but no live kernel patch or Windows driver replacement was made.

The scoped alternative uses the existing Windows usbipd and standard WSL Linux
`cdc_ncm`/`cdc_acm`, keeping the same native gadget and host boot. Its supervisor
has a 600-second acceptance deadline, stops only its recorded console owner,
binds the exact composite device, and may undo only the GUID it proved it owns.
Failed attempts restore the original USB inventory and an actual COM3 challenge.
The immutable evidence records all three attempts:

| Attempt | Actual result | Retention / console outcome |
| --- | --- | --- |
| 01 | Bind passed; attach refused because the selected WSL distribution had stopped. | Owned GUID unbound; original inventory restored; session08/PID4660 answered the unchanged host boot. |
| 02 | Attach passed; operator observed 3/3 replies in both directions and a 59,283-byte HTTP transfer with the expected digest. | PowerShell's active-file sharing error produced an empty acceptance file. Guard rejected the JSON, unbound its GUID and recovered COM3 session09/PID15844. Empty evidence is preserved. |
| 03 | Fresh attempt passed the serial challenge, byte-count/digest proof and final owner/inventory checks. | **Retained at 15:15:57.497 UTC (17:15:57 Kyiv)**. WSL foreground session11/PID12000 owns `/dev/ttyACM0`; session09 was stopped and recovery10 was not needed. |

Attempt03 nonce is `711267fac0fe43958a09317ec03d96b6`, owned GUID
`813efda7-1d4f-4553-be2f-cebc95024105`, acceptance SHA256
`7f0f43dfdb790fad8c74ce3ff67e26ac697ba651bb360cf7e32e4877004027bf`.
WSL interface `enx023112180001` uses 172.31.0.1/24; Switch usb0 retains
172.31.0.2/24. This is a host-to-host delivery channel, with no guest-network,
throughput or Internet-routing acceptance. The saved serial proof directly
contains Switch-to-WSL 3/3 ping; the opposite direction is also reported by the
sole operator. See [attempts01/02](evidence/p1-native-ncm-physical-20261218/usbipd-attempts-01-02/),
[retained attempt03](evidence/p1-native-ncm-physical-20261218/usbipd-attempt-03/)
and [independent review/readback](evidence/p1-native-ncm-physical-20261218/usbipd-review/).
Only the coordinator operates USB, network configuration or the sole console.
Current ownership is an observed checkpoint, not permission to reuse a PID
without checking its identity. The later physical S31 start is recorded below.

## S31 storage and memory admission

The source rootfs is 3,221,225,472 bytes,
SHA256 `32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
Its 64-KiB sparse occupancy estimate, 1,880,293,376 bytes, leaves insufficient
room for a conservative full guest/GPU/host budget. The selected candidate is
a 682,305,938-byte compressed indexed base, SHA256
`91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f`.
The production C reader reproduced the entire original logical-disk digest;
68 independent oracle/negative cases pass in optimized and sanitizer builds,
and ARM VirtIO smoke controls pass. The guest still sees ordinary virtio-block
and original disk bytes. A separate bounded COW has a 256-MiB total-file cap
including its metadata. Its heap metadata/decoder budget is accounted separately.
See [compressed-backend qualification](https://github.com/Garyu-tt/skrillex/blob/ca50e42cce43be5c353cd2c5b7d26c8f42e0abfc/docs/P1-COMPRESSED-BLOCK-QUALIFICATION-20261218.md).

The [admission tool](../tools/p1/native-memory-admission.md) uses **MemFree**,
preserves all CmaFree plus an explicit host reserve, reserves the full guest,
bounded COW, backend heap, runtime and GPU resource budgets, and compares peak
startup with steady execution. It does not credit MemAvailable, Cached or
reclaimable ramfs. Prestage and poststage accounting must be chosen explicitly
so an already resident compressed base is not charged twice. The accepted
LD16 ABI currently requires at least 1536 MiB; 1024 MiB is not an available
configuration merely by changing a CLI argument.

The historical 14:16 UTC sample was MemFree 3,481,124 KiB, CmaFree 515,072 KiB,
MemAvailable 3,891,120 KiB and no swap. With the documented policy allowances,
the old input lifetimes fail admission by 53,416,621 bytes. Qualified early
release after RNG setup removes 101,479,085 bytes of duplicated kernel/initrd/
native ELF inputs before steady execution, producing only 48,062,464 bytes of
arithmetic headroom on that old sample. This is a necessary capacity check,
not a measured native NVIDIA allocation bound or launch authorization from a
stale sample.

The [actual staging packet](evidence/p1-stock-compressed-s31-20261218/staging-01/)
now preserves a 15,927-byte immutable prefix of active serial11, its first
12 sent-once command receipts and the pinned sender's files. All 30 exported
artifact identities and 12 command hashes were checked. It records the actual
BusyBox prestage gate: raw0, MemFree 3,562,938,368 bytes, all 527,433,728 bytes
of free CMA preserved, 168-MiB host/staging allowance and **4,386,816 bytes**
remaining beyond the explicit reservations. This is a necessary capacity
result for that sample, not the later poststage admission or a GPU bound.

The full compressed base arrived in a separate 704-MiB tmpfs at
`/run/p0/p1-proshka-s31-01/base`. Device SHA checking returned raw0 before the
mount became read-only. The observed file is device 19/inode 37783, mode 0444,
one link, 682,305,938 bytes and 1,332,632 allocated 512-byte blocks, or
682,307,584 resident bytes. Auxv reports the actual 4096-byte host page size.
Original initrd and the preceding runtime addon `04701500...` also passed
device SHA checks with raw0. The original 15,128,968-byte S30 kernel is reused,
with digest `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be`.

The base transfer's device UTC timestamps are 15:23:35 to 15:23:58. The sender
separately records a 23.144307636-second monotonic transfer interval. These are
distinct clock observations; no cross-clock duration is inferred. This is one
verified artifact delivery, not a sustained throughput benchmark.

The [next immutable prefix](evidence/p1-stock-compressed-s31-20261218/preflight-01/)
contains 28,541 bytes and preserves the earlier prefix unchanged. All 16 new
exported artifact identities, five sent-once commands, 71 original dependency
checks and 23 final-runtime checksum entries were independently checked.
The exact new RDSSP addon was delivered and unpacked with raw0. Its executable,
manifest and checksum-list hashes match the qualified v3 build.

The packaged synthetic native preflight ran at device UTC 15:41:58–15:41:59,
raw3 at expected HLT after eight instructions and one call. NVIDIA OpenGL
4.6.0/32.3.1 on Tegra X1 rev B created and destroyed three contexts with zero
backend failures. Its stdout is 129 bytes: 127 host-diagnostic bytes followed
by `cI`. The single presenter frame has resource0 and zero guest GPU commands,
fences or guest-copy activity: it is cleanup blank output, not guest rendering.
MemFree afterward was 2,776,584 KiB, with CmaFree 515,072 KiB and no swap.

The [final launcher review](evidence/p1-stock-compressed-s31-20261218/launcher-review/REVIEW.md)
accepts source SHA256
`a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420`
for the concrete owned host; all 14 host controls and 28 output hashes are
verified. These controls are GNU/POSIX; target BusyBox behavior and actual
poststage admission have separate physical evidence. S31 had not launched
within either preparation snapshot above.

**S31 started on the Switch at 15:49:57 UTC (17:49:57 Kyiv)**. The
[immutable start packet](evidence/p1-stock-compressed-s31-20261218/start-01/)
now verifies the actual launch: 40,138-byte archive, SHA256
`7c7edc7395f1a945277bfcf9082d7c895e01ad6aa1ebd5839e76f42a04ed962f`,
all 35 regular members, 21 exported artifact identities and nine sent-once
command receipts. Target BusyBox syntax/plan/launch returned raw 0. Archived
launcher and runtime manifest match their qualified pins; the 27 arguments
match both the reviewed plan and actual runner cmdline.

Supervisor PID 14097 and runner PID 14550, start time 6181371, belong to the
unchanged host boot. The runner's PID/start time remains identical before
and after BusyBox exec'd the ARM64 loader. The final poststage gate accepted
with **8,552,448 bytes** beyond all stated reserves, and replaying its saved
input reproduces every field. The new COW mount appears after that decision;
its logical file size 268,382,208 bytes is within the complete 256-MiB cap.

The immutable device capture spans 15:53:16–15:53:44 UTC. It preserves runner,
serial and memory prefixes of 106,530, 8,865 and 558 bytes. Last printed
progress is 176,239,246 instructions / 21,518 calls, with no final stop or
frame in the prefix. All eight memory samples preserve free CMA 515,072 KiB;
VmHWM reaches 221,536 KiB. These early observations are not a final memory
peak or guest result. The original kernel reaches FXSAVE selection; KDE and
guest rendering remain unaccepted.

The first archive export failed when BusyBox tar tried to find external gzip,
leaving a separately preserved zero-byte file. A fresh export using explicit
BusyBox applets produced the verified archive; the error and correction remain
in the serial evidence. The run was not replaced or given guest input during
export. Preserve the existing ramfs evidence, previous runtime and rollback
bundle. At that historical checkpoint, the serial capture continued beyond
the saved prefixes; its final outcome is sealed below.

## Physical S31 final result

The [final packet](evidence/p1-stock-compressed-s31-20261218/final-01/README.md)
preserves the original device archive, SHA256
`7ca30673f3d60e1773d30c61cc84b40814c7fd41c238520ab25f54e083e047c7`, and all
57 device file checksums. Its 71 tar entries are 65 regular files, one FIFO
and five directories. The 66 nondirectory payload records in
`archive-members.json` include the FIFO, which is intentionally not
materialized. The 40-file transport archive and 39 exporter seals also
match. The verifier checks 18 once-only receipts and exact continuity with
the original start packet, without executing any saved command.

The final 28,108-byte UART, SHA256
`ae4dae743e3eb4931537b40850532d5158edf2e5b24a87f4f5ef44a882b8bc20`, matches
the pre-stop panic capture. It records `/init` at guest time 298.837773,
the original libc ISA rejection, and PID 1's exit 127 followed by kernel
panic at 298.982005. Both W+X checks passed. This physical result corroborates
the original gzip-initrd hosted ISA failure; it is separate from the
expanded-initrd hosted PMINUB stop.

Command 0038's first stop attempt failed before sending a signal because the
host lacked the requested `/proc/.../children` file. Its empty output file is
not evidence of no children. Command 0039 then guarded the unchanged host
boot, PID/start time, cmdline, preserved panic and unused stop-request record
before sending TERM. The actual device marker occurs once. The device
records stop/end at 17:27:07 UTC; Windows records the command receipt at
17:27:12.224282 UTC. These are distinct clocks, so no cross-clock duration or
causal inversion is inferred. The final process snapshot confirms all three
owned run processes absent, and the supervisor preserves raw 143 separately
from the guest panic.

All 195 memory samples preserve runner PID/start time. Maximum sampled VmHWM
is 221,536 KiB, maximum VmRSS 220,756 KiB, minimum MemFree 2,563,748 KiB and
every CmaFree sample is 515,072 KiB. These observations do not replace a fresh
admission gate for a new runtime or larger initrd. The last periodic
3,228,682,856 retired / 396,954 calls is not an exact terminal or panic count;
no final=1 accounting record was emitted. All saved fault/overflow flags are
zero. The sole producer/consumer frame has resource 0 and establishes only
the cleanup clear path, not a guest desktop or accelerated rendering.

The final COW record is 268,382,208 logical bytes, 400 allocated 512-byte
blocks, SHA256
`e0ff972dfd638fd0085bfb92a4f8dc8230a3a8a3643cab2f3aa49e5206361a71`.
Its metadata and checksum are in the immutable device snapshot; a separate
overlay export preserves the contents without rewriting that snapshot.
Preserve the device copy, original base and previous rollback configuration.

## Scope and rollback

Physical S27 shell, S28 dynamic userspace, S29 Alpine/block I/O and S30 original
GPU-driver loading are separate accepted scopes. QEMU KDE and native NVIDIA
presenter controls are useful component evidence. None demonstrates KDE or
accelerated guest rendering on the Switch.

Keep S27's exact kernel/initramfs/runtime bundle, working A-slot, common IPL and
SD unchanged. New attempts use fresh RAM directories, explicit source/input
hashes, bounded execution, preserved logs and a verified serial owner. Do not
delete original evidence to free memory without first identifying and safely
exporting that exact data. See the [shared queue](P1-TASK-QUEUE.md).
