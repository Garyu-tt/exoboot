# P1 Alpine base userspace image — 18 December 2026

**Qualification:** these historical runs use the custom diagnostic P1 kernel.
They isolate translator/userspace failures; they are not acceptance of an
unchanged distribution kernel or the complete target guest OS. P1 acceptance
requires a stock distribution kernel and stock userspace, without guest source
changes or workaround packages.

A complete official Alpine Linux 3.25.1 x86-64 **base** rootfs is packaged for a
separate RAM guest. Its existing dynamic BusyBox, musl, apk package manager,
installed database, CA bundle and repositories remain unmodified. It is not KDE
and does not establish a working guest network or hardware GPU acceleration.

The corrected image reaches its dynamic distribution shell in QEMU TCG with the
expanded P1 kernel. The real guest prints release `3.25.1`, architecture `x86_64`,
`apk-tools 3.0.12-r0`, and all 16 installed package names. Each command exits zero;
`P1:ALPINE local-userspace PASS` and `skrillex-alpine#` follow. The original 60 s
QEMU bound ends with timeout 124 after the shell is idle. No physical acceptance
is claimed by this packet. Skrillex validation is tracked separately.

## Inputs and output

| Item | Bytes | SHA256 |
|---|---:|---|
| Official minirootfs archive | 3722961 | b1382140c8e6c1b83d2aa7a1e2f1ea96d049110e9e75f79ea64af63ec0fa5a53 |
| Generated image 03 | 3833975 | fed56e62acb742b060c80f5347e5c50e6cde0516bc6b104e7f9932787d0032b2 |
| Uncompressed newc | 8750080 | 717f0de7957368cf5db51a43bd652135da8bad172083542d0d228ded9f9b56b3 |
| Expanded P1 kernel | 2413568 | de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59 |

The source was downloaded from the official Alpine release server and compared
with its SHA256 file. `metadata/alpine-input/download.json` records that transfer;
no GPG verification is claimed. Kernel build provenance belongs to the root
integration work; the QEMU receipt checks its exact input hash.

An independent tar-versus-newc parser compares all 520 named source members.
Every regular file and symlink payload, mode, owner and timestamp matches. The
only added paths are `init`, `p1`, `p1/busybox`, `dev/pts` and the four console
nodes. Their device major/minor values are checked. The verifier is a separate
parser run by the same implementation agent, not a separate human review.

## Preserved corrections

The first QEMU attempt stopped before PID 1 could start: naming the accepted
minimal BusyBox helper `rescue-busybox` broke its applet dispatch. Image 02 uses
`/p1/busybox` and reaches all distribution checks and the dynamic shell.

During image 02 testing, APK 3 attempted repository refresh when `apk info` was
used without options. The network-disabled guest printed DNS failures and still
listed installed packages. Image 03 explicitly invokes `apk --no-network info`.
It only queries the local database, with expected warnings for absent repository
caches. These are not successful repository fetches. The original attempt's
logs and recipes remain unchanged under `metadata/alpine-rootfs-01` and `02`.

`metadata-evidence.tgz` retains every recipe revision, image manifests, original
QEMU failures/corrections and the final QEMU result. The packaged final image is
retained alongside it. Five tests cover preservation, unsafe paths, parent
symlinks, duplicate names and refusal to replace distribution files.

## First actual Skrillex run

The exact image 03 and P1 kernel were executed by hosted Skrillex `e190f7f`.
The real guest reaches `/init`, runs the distribution's dynamic `cat` and `uname`,
and prints `3.25.1` and `x86_64`. During `apk --version`, the reference engine
stops at unsupported instruction `0f 12 d0`, MOVHLPS, at RIP `0x7f52013a42d2`.
The run ends with status 3 after 233.196931 seconds and 272,759,987 retirements.

The 14-byte diagnostic context uniquely matches offset `0x392d2` in the official
`lib/ld-musl-x86_64.so.1`, SHA256
`cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647`.
The opcode's AT&T disassembly is `movhlps %xmm0,%xmm2` (destination XMM2).
Full register/XMM state, UART, launcher, exact source/kernel/image identities and
surrounding disassembly are preserved under `reference-stop/`; its archive is
`reference-stop.tgz`. This is a translation blocker, not package-manager
acceptance. The distribution binary was not patched to avoid it.

## Replay after MOVHLPS support

The unchanged image 03 and P1 kernel were rerun with exact clean runtime commit
`8eb31b3225ed82584c4122ce172e235292c6742a`, tree
`98c1403896f2e8619b2e928aff144ec75ef5d135`. The hosted executable is SHA256
`bd2a1d7a80b3b6ee431cf6f1c5157764da490ad07be946e6b20a5c299882745f`.
That candidate implements MOVHLPS/MOVLPS but deliberately does not implement
the following PADDQ instruction.

The real guest passes the original MOVHLPS instruction and advances five
instructions before the next unsupported opcode, `66 0f d4 c8`, PADDQ, at RIP
`0x7f52013a42ec`. It ends with status 3 after 240.573182 seconds and 272,759,992
retirements. At that stop, XMM2 contains the copied low 64 bits and preserved
upper 64 bits: `080000000000000030b1c40e67550000`. The serial log is unchanged
because both stops precede the APK version output. APK acceptance is still
pending the next translation correction.

The exact launcher, input/source checks, process identity, serial, runner trace
and result are in `movhlps-fixed-paddq-stop/`. Their original transport archive
is `movhlps-fixed-paddq-stop.tgz`, 7199 bytes, SHA256
`c3f75698123d67e7a22fb3a449a963fb33f21ba1455edf5cafdfc4be9a3cae0e`.
This preserves the observed predecessor and successor boundaries for the CPU
regression work without changing the official distribution binaries.

## Replay after vector fixes

Exact runtime `a6b32be83755ba734ef5290e33118e7c690c81bb`, tree
`4459438e18bf97fa43a972690c65eb48c73bd863`, passes MOVHLPS, PADDQ and the
observed SHUFPS copy path. Its reference executable has SHA256
`69fe1a9c13cff301ba90879b3b6370eb73de08d9844081961b580a47c787f3b4`.
The unchanged image 03 advances to 274,703,925 retirements and then stops at
`66 0f 7e c0`, MOVD from XMM0 to EAX, RIP `0x7f5200ee941d`, during APK startup.
The actual exit is 3 after 233.097405 seconds; no completion-triggered stop fired.

That diagnostic byte context appears in the official `usr/lib/libcrypto.so.3`
at file/vaddr `0x18141d` and in `usr/lib/ossl-modules/legacy.so` at `0x257d`.
The first ELF has SHA256
`562391bace1db9f892b4c99fbba2d682b0035eb0374fe7e90e073c7189297c19`.
Its disassembly identifies the OpenSSL CPU-capability initialization path,
including another MOVD from XMM1 to EAX nearby. Attribution to libcrypto is an
inference from dependency startup and the matching capability-array address;
the byte sequence alone is not a unique ELF identification. No guest memory-map
snapshot was captured. The complete raw evidence and disassembly are retained
under `vector-fixed-movd-stop/` and its 8993-byte archive, SHA256
`4651be143c1fb0732b004922d461f9de41abeab154028811b381dd38308277a9`.

The independent block image 05 passes its complete ext4 read/write/remount gate
under this same runtime before reaching the same APK MOVD boundary. See the
adjacent `p1-virtio-blk-20261218` packet. APK version/listing on Skrillex remains
unqualified until that next CPU correction and replay.

## Replay after MOVD support

Exact runtime `dd695d8ac60fc93ca94a46e33f37c0f932e13420`, tree
`3c2b0529cac1fe59c143c6001c822b3bfd472ecb`, executable SHA256
`f83ec7cb3386fd5a8c0edb2225ce1d6f843f48a11c19cf5e0d58c08250403271`,
passes both observed MOVD register transfers. The unchanged image 03 advances
21 instructions to `f3 c3`, REP RET, at RIP `0x7f5200ee94c2`, retirement
274,703,946. It exits 3 after 234.094987 seconds. The context matches the return
from the same unmodified OpenSSL capability initializer at inferred libcrypto
offset `0x1814c2`. No guest workaround was applied. APK output is still pending.

Raw logs, exact source/input checks and disassembly are in
`movd-fixed-rep-ret-stop/`. Its original archive is 8840 bytes, SHA256
`e0a262b09b232ab911d7995387242f4902aa03310f8e41c73c9a4f5fdfdf6dba`.
The paired block-image replay again completes ext4 read/write/remount before
the same REP RET stop; see its independent final-disk verification in the
adjacent VirtIO-blk packet. Both bounded processes ended naturally with their
recorded unsupported-instruction status and were not restarted on recovery.

## APK commands pass after REP RET support

Exact runtime `80f7f74a66e60e5d82e129195f9e188bc940597c`, tree
`37ec5d123e6132574a85ab265f0514eec7c24e3e`, executable SHA256
`0e85e3572d6e9a32cec674ac9a808ef9845314f648d84df826668bf34479e458`,
passes both original APK commands on the unchanged image 03. The guest prints
`apk-tools 3.0.12-r0, compiled for x86_64.` and lists all 16 installed packages.
Both commands return zero and `/init` prints `P1:ALPINE local-userspace PASS`.
The expected missing-cache warnings concern the offline package database test;
this run does not establish DNS, HTTPS or package download.

The subsequent exec of the distribution's dynamic shell reaches an unsupported
RIP-relative MOVAPS memory load before its prompt: bytes `0f 28 05 cc 41 05 00`,
RIP `0x5572771fdf2d`, retirement 297,745,869. The bounded reference run exits 3
after 264.094822 seconds; no completion-triggered termination fired. This is a
later translation boundary, so complete interactive-shell acceptance remains
pending. The custom P1 kernel still makes this a diagnostic userspace result,
not acceptance of a stock full distribution or execution on the Switch.

The exact context uniquely matches `/bin/busybox` offset `0x4cf2d`; its 812800
original bytes have SHA256
`3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b`.
The readonly constant at ELF address/file offset `0xa1100` contains sixteen
`02` bytes. PT_LOAD mappings imply runtime address `0x557277252100`, aligned to
16 bytes. The original archive member is byte-for-byte identical; guest memory
maps and CR0/CR4 were not separately captured. The following MOVUPS store is
shown in the disassembly but was not yet executed.

Complete logs, the launcher, source/input checks and explicit witness
qualification are in `rep-ret-fixed-apk-pass-movaps-stop/`. Its original archive
is 9078 bytes, SHA256
`4d2b3b767000cfa3d004db0489d30f6f69a0b5e941305f5990bdf304a0815b2b`.
The already completed block test was not repeated for this runtime.

## Full local userspace gate after MOVAPS support

Exact runtime `12c7a275390532962ce67cfb9d9f23323a147872`, tree
`29ffce86a9e858b3d9eb9bb30f0de04233fb0e30`, hosted executable SHA256
`3c4b575409fa6b5c1c1085a3fa89c3b1080678830a6a76263079ecdbe4c950a0`,
reaches every ordered acceptance marker on the unchanged image 03 and custom
P1 kernel. The original distribution `cat`, `uname`, `apk --version` and
`apk --no-network info` all return zero. The original dynamic BusyBox shell then
prints `skrillex-alpine#`. No guest command input was sent during this test;
command/echo interactivity on physical hardware is a separate gate.

The supervisor observes completion at `2026-12-18T04:47:21Z` and sends SIGTERM
only to its owned timeout process. Its recorded status is `-15`, elapsed
265.107428 seconds. This is an intentional completion stop, not an unsupported
instruction, a timeout failure or a physical exit status. The previous
instruction boundary is passed; no new stop is observed before the prompt.
The last periodic progress record is 296,312,668 retirements; a final retirement
count was not emitted after the supervisor stopped the process.

The original UART contains 7145 bytes, SHA256
`83b0cec96ed450b01944a7d44d67cddcafdb2afe8a365ef350267ad15b25fef2`;
the 4454-byte runner log has SHA256
`b5d673d0d99b8007fc20eddbee62b998c325de12b943a70afeafdfbb82a8d1e9`.
The receipt, strict source/input checks and launcher are in
`movaps-fixed-local-userspace-pass/`. Its original archive is 7524 bytes,
SHA256 `b5b177c72554d74bcb83b670929c03a55c9ab956e4953369a3e4c524272880c2`.

This completes the hosted local-userspace diagnostic gate. It does not claim
a stock distribution kernel, matching Ubuntu userspace, networking, graphics,
KDE, physical execution or hardware acceleration. Original Ubuntu kernel cold
boot is tracked independently in `../p1-stock-ubuntu-20261218/`.
