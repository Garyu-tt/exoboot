# P1 Alpine base userspace image — 18 December 2026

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
