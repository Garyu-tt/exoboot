# P1 continuation — Proshka, 18 December 2026

The active target is unchanged x86-64 Linux reaching KDE on the physical
Nintendo Switch, then verified graphics acceleration. Preserve original kernel
and distribution packages. Hardware adaptation belongs in Skrillex, Exoboot
and their native backends. Continue Windows/other guest compatibility under
the same rule. The accepted `/init` and shell results are milestones.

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
BusyBox execution still a distinct preflight.

Skrillex continuation is [PR #1704](https://github.com/Garyu-tt/skrillex/pull/1704).
The recovered native v2, connected software frame receiver, latest input work,
SHUFPD compatibility, cache prefix revalidation, opt-in executable fingerprint,
verified compressed block base/COW and early input-buffer release are integrated.
Published head `ca50e42cce43be5c353cd2c5b7d26c8f42e0abfc` matches local
`1dc6acf859f45975dc6e5e7205c22db920eedcbb`, tree
`bc814da3ccf892b46fa3b0ec1f425bf96f076f81`. The complete ARM64 runtime freezes
source `0b1b649646da9191bdf2c2de7f8fe2d292a6abc6`; the later published change
records the completed hosted result. Its
[build/qualification packet](evidence/p1-integrated-native-runtime-compressed-proshka-20261218/)
pins the 523,488-byte binary to SHA256
`aaea0e278d9a0051f34393722477a5fe429474f16373927cddeb060a650786c7`
and the 4,374,137-byte complete addon to
`04701500a199ebd7a7f7ff798f54b968b1b6bde1bc69fc87b1905cda5d19e465`.
All 196 exported text-record hashes and the runtime manifest hash were checked
locally. The packet qualifies the ARM64 build/components, not physical guest
execution; target preflight and S31 still need separate receipts.
GitHub API commits have different
metadata from local commits; exact tree equality establishes publication identity.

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
runner predates executable fingerprints, so the exact live F3 instruction is
not yet attributed. See the
[complete hosted result](https://github.com/Garyu-tt/skrillex/blob/ca50e42cce43be5c353cd2c5b7d26c8f42e0abfc/docs/evidence/p1-stock-software-capture-20261218/README.md).
The next original-image run must use the opt-in fingerprint and fresh writable
state; compare the stopped code digest with original ELF bytes before assigning
the fault. Do not relaunch the completed directory
`/srv/mirbi/memory/projects/p1-proshka-20261218/stock-desktop-capture-01`.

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
without checking its identity. The physical S31 guest has not launched.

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
stale sample. Root is preparing delivery through the retained transport; the
stock-input transfer has not yet been recorded as complete. Measure fresh
MemFree/CmaFree, actual staged residency, runtime hash and target preflight
immediately before S31. Keep the existing ramfs evidence and rollback bundle.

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
