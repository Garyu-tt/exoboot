# P0 physical Linux progress — session 2026-12-17

## Confirmed milestone

**Physical sample 27 executes the x86-64 guest `/init`, provides an interactive
shell, returns `uname -m` = `x86_64`, and renders the actual response in the
active Nintendo Switch framebuffer.** The concise current
[handoff and exact working inputs](P0-PHYSICAL-SHELL-20261218-HANDOFF.md)
identify the accepted build and retained reproduction bundle.

The Switch Lite remains on the existing Exoboot/L4T ARM64 Linux
`4.9.140-l4t #139` RAM host. Native Skrillex source `19f53a8` executes the
diagnostic Linux `6.12.117-skrillex-p0` guest with the separate musl BusyBox
image `76702db1`. A single verified FIFO command returns a fresh nonce block,
standalone architecture/kernel results, computed arithmetic `346`, and a later
`skrillex-p0# ` prompt. This is the guest's command response; the host prompt is
`HOST-ARM64-p0#`.

Twenty-seven physical samples are preserved: six original Ubuntu-input runs,
twenty minimal-kernel runs with the original glibc image, and the successful
musl-image sample 27. S12–S26 reached `Run /init as init process` and the BusyBox
ELF startup without an init-body witness. Their exact observations are unchanged.
S27's actual init body and shell response use a separately pinned image and are
not substituted into those earlier records. The Ubuntu compatibility target and
independent direct bare-metal receiver admission remain separate future work.

The real `/dev/fb0` pixel capture contains the init banner, command echo and
fresh response block. Display readbacks identify `tegra_fb`, fb0/state `0`,
active `tty1`, brightness `150`, and bl_power `0`. The retained PNG is an exact
pixel decode and rotation, with no synthesized text. This verifies rendering
on the active physical display path; no optical photograph was obtained.

After the successful challenge and screen capture, S27 ended at its original
600-second TERM deadline: raw status `143`, host uptime `16314.12` → `16914.16`
(600.04 s). The final UART retains the full accepted response followed only by
`random: crng init done`. There was no second input or unsupported/page-fault
stop. This is a completed bounded acceptance run, not a persistent guest service.

The [clean musl build evidence](evidence/p0-musl-shell-20261218/README.md),
[separate hosted diagnostic](evidence/p0-reference-linux-20261218/README.md)
and [preserved boot bundle](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle.tar.gz)
retain their distinct execution/build scopes. Newer source `796464f` has only an
original-input hosted page-fault observation and was not used for physical S27.

The [Launch action receipt](evidence/p0-physical-linux-20261217/first-physical/47-launch-p0-v1.json)
records Exoboot Launch at **2026-12-17 22:39:39.625847 UTC**. Root observed
USB ACM COM3 at **22:39:50 UTC**. The raw serial captures below independently
contain the host responses and sample results. This pair of timestamps is not
a measured input-to-display latency result.

## Actual host and inputs

The serial evidence identifies `Nintendo Switch Lite`, `nvidia,vali`,
`nintendo,hoag`, `nintendo,nx`, and `nvidia,tegra210b01`. Host `uname` reports
`4.9.140-l4t #139 ... aarch64 GNU/Linux`. Boot ID:
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`.

The observed command line selects
`/switchroot/p0-skrillex-20261217-v1/`, `rdinit=/init`,
`root=/dev/ram0 rootfstype=ramfs`, `pmc_r2p.action=bootloader`, and
`fbcon=map:0`. The first host response records successful hashes for all six
inputs, including both XUSB firmware blobs, the host BusyBox, Skrillex runner,
guest kernel, and guest initramfs.

| Input | Bytes | SHA256 |
|---|---:|---|
| Recovered ARM64 `uImage` | 10,359,243 | `db359bbdc26eb593a9ec44a8d02413c62b0801c851c4e609a3c54b7d789cebba` |
| Fresh host `initramfs` | 17,537,974 | `1251e5a048a40bed0f5053a3d49353a3279649440b4cff6e78c30124c349dbf6` |
| `/p0/ld16-fixed-replay` | 926,152 | `4e896162cc16c3c54b4aa78a267d4c33d1c1beb6e413a5bdbf7b47ac7dcd6a67` |
| `/guest/bzImage` | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| `/guest/initramfs.gz` | 1,063,719 | `f70507a9ce1f00baac2b7b4c6b087221154edade07dabd3509e5e231515b355c` |

The fresh host generator is from Skrillex
`cb2c5ceed864cee807c81025b65bd5c369c08fb1`; the packaged native runner was built
from reviewed Skrillex `366337e59c799df2ec7b2c2d0fc3b1fbcde3dc68`, as recorded
in the [native runner build receipt](evidence/p0-physical-linux-20261217/first-physical/hosted-366337e5-build-receipt.json).
The exact generator command and output identities are preserved in
[ram-host-v1-build.json](evidence/p0-physical-linux-20261217/first-physical/ram-host-v1-build.json)
and [ram-host-v1-manifest.json](evidence/p0-physical-linux-20261217/first-physical/ram-host-v1-manifest.json).
Their build-time `physical_execution` / `physical_execution_verified` false
fields remain unchanged. The later physical observations are separate records.

**Receipt import correction:** the initial progress commit imported a
normalized copy of `ram-host-v1-build.json` (3,126 bytes, SHA256
`ee0c36b66eaf1cd43678b25e8abb9fb7684f233abefb619901225162d8738275`).
A separate corrective commit restores the exact Windows original: 3,191 bytes,
SHA256 `718821c24b694b2119a556d4813818500e0abd98b8908fb5bcb59efa3d42b2ce`,
66 CRLF pairs and no final newline. The earlier import converted CRLF to LF and
added one final LF. Parsed JSON contents are identical; input, output and
manifest hashes are unchanged. This corrects evidence serialization only,
without a new build or physical run. The earlier commit is retained in history.

## Completed Ubuntu-input samples 01–06

Samples 01–06 use a 1,536 MiB guest and profile 16, no attached guest disks,
and guest stdin redirected from `/dev/null`. Samples 01–03 use the original
fixed native runner; the comparison variants are identified below. The RAM
host performs no
SD mount or rootfs transition. The raw captures record no guest shell input.

| Sample | Guest instructions retired | Runner calls | Native syncs | Host uptime interval | Raw exit status and boundary |
|---|---:|---:|---:|---|---|
| 01, one automatic sample | 1,453 | 64 | 83 | 2.38 → 2.50 s (0.12 s) | `3`; runner-call limit reached |
| 02, explicit bounded sample | 8,000,000 | 2,855 | 170,788 | 157.61 → 166.51 s (8.90 s) | `3`; configured retired-instruction limit reached |
| 03, longer bounded sample | 352,159,162 last reported | 44,866 last reported | 90,170,000 last reported | 229.18 → 829.21 s (600.03 s) | `143`; preconfigured TERM timeout |
| 04, reference | 8,000,000 | 2,855 | Not reported | 1187.13 → 1197.90 s (10.77 s) | `3`; retired-instruction limit |
| 05, regular native | 8,000,000 | 2,855 | Not reported | 1207.09 → 1223.42 s (16.33 s) | `3`; retired-instruction limit |
| 06, fixed native / two-way cache | 8,000,000 | 2,855 | 143,746 | 1378.65 → 1387.57 s (8.92 s) | `3`; retired-instruction limit |

Sample 01 has no guest serial output. Sample 02 contains the KASLR message
quoted above. Its final RIP is `0x0000000005012711`. Raw status `3` is recorded
as returned; neither sample is presented as a completed guest boot or a clean
guest shutdown. The elapsed intervals are differences between captured
`/proc/uptime` values, not an end-to-end performance certification.

Sample 03 was started once in the background with a 3,200,000,000 retired
instruction cap, 440,000-call cap, and `timeout -s TERM -k 5 600`. Its start
command is present at the end of capture 02. The complete exported status and
logs confirm that the predetermined timeout ended it with raw status 143 and
final runner text `Terminated`.
The last progress entries are 336,151,994 / 42,912 / RIP `0x0500cbe4`,
344,155,578 / 43,889 / RIP `0x05000f05`, and
352,159,162 / 44,866 / RIP `0x05000da5` (retired / calls / RIP).
The last native-sync line is 90,170,000. These are last printed counters,
not exact totals at termination. Guest serial still contains only the KASLR
message. No unsupported-instruction stop or guest `/init` is reported.
The [complete sample archive](evidence/p0-physical-linux-20261217/first-physical/samples-01-03.tgz)
preserves all 17 regular log/status members;
[its index](evidence/p0-physical-linux-20261217/first-physical/samples-01-03-index.json)
records every member's size and SHA. The third cumulative capture retains an
unsuccessful initial tar/gzip export and the subsequent successful export.
Those transport events are separate from the guest execution outcome.

## Current performance investigation

The 600-second native-engine run did not reach a later guest boot witness.
This establishes a wall-time limit for the attempted configuration; it does
not by itself diagnose a decoder defect or prove that guest execution was
semantically correct throughout. The existing supported reference target was
built for AArch64 from the same Skrillex source, with no source changes:
[reference-build-receipt.json](evidence/p0-physical-linux-20261217/first-physical/reference-build-receipt.json),
[build log](evidence/p0-physical-linux-20261217/first-physical/reference-build.log),
and [ELF inspection](evidence/p0-physical-linux-20261217/first-physical/reference-readelf.txt).
Its static ELF is 925,680 bytes, SHA256
`e3ff307516f6a92096b52b30984fd40ff96d099b1ecda40ab58c1cc0b8850d79`.
Root verified that hash after transfer to a separate RAM path on the same host.

The [complete comparison archive](evidence/p0-physical-linux-20261217/first-physical/samples-04-06.tgz)
and [member index](evidence/p0-physical-linux-20261217/first-physical/samples-04-06-index.json)
verify samples 04–06 directly. Sample 04 uses `reference`; sample 05 uses
`native` with the same new ELF. Sample 06 uses a separately built fixed-cache
ELF with the existing `SKR_X64_FIXED_CACHE_2WAY=1` option. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/fixed2way-build-receipt.json)
records 926,216 bytes, SHA256
`61c619eabd072ed05564fb7e10476e4317d9e8de61f74ed893d890cc70792a35`.
All three builds use the same Skrillex source commit; no product source was
changed for these comparisons.

Samples 02, 04, 05 and 06 each finish at 8,000,000 retired instructions and
2,855 calls, with the same reported RIP `0x05012711`, memory field
`0x05033c38`, and RCX `0x32`. Their guest serial files are byte-identical
45-byte KASLR output. The complete sample 04 and 05 runner logs are also
byte-identical. This establishes agreement in the recorded fields and logs,
not complete machine-state equivalence.

The recorded elapsed times are fixed native 8.90 s, reference 10.77 s,
regular native 16.33 s, and fixed two-way 8.92 s. The two-way cache reduces
reported syncs from 170,788 to 143,746 without a material elapsed-time gain in
this sample. These single bounded comparisons demonstrate no useful speedup
for the cold-start problem. Guest `/init` and an interactive guest shell remain
unverified. A separate minimal x86-64 Linux source artifact was prepared
to reduce diagnostic cold-start cost; sample 07 records its distinct result below.
The Ubuntu kernel identified by `fc6f2a37...` remains the unchanged primary
compatibility target and has not completed boot.

## Minimal-kernel diagnostics, samples 07–27

Sample 07 uses a separately built **Debian Linux 6.12.117-1** diagnostic kernel,
1,168,384 bytes, SHA256
`5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7`.
Its source, configuration, final build and clean reproduction are recorded at
[Skrillex `8a90763e`](https://github.com/Garyu-tt/skrillex/tree/8a90763ed174fca36645e8dc039864b35d9c76ca/docs/evidence/p0-physical-linux-shell-20261217/minimal-kernel).
The paired `vmlinux` SHA256 is
`7aa8ea8008c66211b06e9ce4db5b6a105974ee8c6a381efe0794005c5c199a06`.
This changes the diagnostic kernel input; it does not replace the primary
Ubuntu compatibility target or establish a successful boot of either kernel.

The actual native fixed runner remains Skrillex `366337e5`, ELF SHA256
`4e896162cc16c3c54b4aa78a267d4c33d1c1beb6e413a5bdbf7b47ac7dcd6a67`.
The guest initramfs remains `f70507a9...`. This sample uses the existing legacy
128 MiB memory layout, no attached disks, a FIFO for guest stdin, and
`--serial-stdin`. The FIFO is preparation for later bidirectional input; no
guest command/response was observed. The exact
[launch07.sh](evidence/p0-physical-linux-20261217/first-physical/launch07.sh)
sets 3,200,000,000 retired instructions, 440,000 calls, and a 600-second TERM
budget with a five-second kill grace. The guest command line is:

```text
console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable
```

| Sample | Guest instructions retired | Runner calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 07, minimal kernel / original fixed native | 12,500,315 | 3,268 | 48,162 | 2449.70 → 2460.23 s (10.53 s) | Raw status `3`; unsupported `FE /1` |

The [complete sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-07.tgz)
and [member index](evidence/p0-physical-linux-20261217/first-physical/sample-07-index.json)
preserve the command, uptime, status, PID, full runner/guest serial files,
exact launch script and kernel transfer log. The stop is
`rip=ffffffff8104e8b2`, `opcode=fe`,
`guest-bytes=fe4d0048837c2410007401fb4881c4`; `fe 4d 00` is the byte-decrement
form `FE /1`. The retained
[decode receipt](evidence/p0-physical-linux-20261217/first-physical/physical-s7-decode.json)
matches the exact pinned `vmlinux` location to `vprintk_store+0x342`,
`dec BYTE PTR [rbp+0x0]`. RBP was not captured; the runner's `memory` field
does not establish the address of this operand. Guest serial is **empty**.
There is no guest `/init`
or interactive guest-shell witness, and this result is not a timeout or the
configured instruction/call boundary. It identified the concrete decoder gap
fixed for the subsequent physical sample 08.

The cumulative capture also retains a transport preparation failure. An
initial 1,539-byte interactive host command was truncated while the BusyBox
shell parser awaited a closing quote. Ctrl-D ended it with an unterminated
quoted-string error. The following preflight found no sample-07 directory or
final kernel path and retained the 1,168,384-byte `.part` file. No guest launch
is assigned to that parser abort. The exact 1,406-byte script was then staged
using short base64 lines; its SHA256
`c84ceb3d3d7839e84d1134f6c64bcb4ed24721a81e480b4f83ebbf1b04699a0e`
and `sh -n` status zero were verified before **one actual sample-07 launch**.
The script rechecked the kernel hash before renaming it and running Skrillex.

The [kernel transfer manifest](evidence/p0-physical-linux-20261217/first-physical/tiny612-transfer-manifest.json)
and [original laptop receipt](evidence/p0-physical-linux-20261217/first-physical/tiny612-laptop-receipt.json)
retain their original bytes and historical transfer-time false execution flags.
The host-printed wire and decoded kernel hashes agree with those records.
[Driver source context](evidence/p0-physical-linux-20261217/first-physical/tiny612-transfer-source.txt)
is normalized LF; its
[line-ending receipt](evidence/p0-physical-linux-20261217/first-physical/tiny612-transfer-line-endings.json)
does not claim that a derived CRLF hash independently proves the executed
Windows source bytes. The kernel, script and sample output remain under
`/run/p0`; no new SD staging or firmware replacement belongs to this sample.

### Samples 08–09: fixes advance physical guest output

Both later samples retain the exact minimal kernel and guest initramfs above,
the legacy 128 MiB layout, FIFO input, and the same command line and limits.
Only the separate RAM runner and its corresponding recorded launch script
change. Each sample has one actual guest launch.

| Sample | Runner source | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---|---:|---:|---:|---|---|
| 08 | `f889b46384cd33f9f322f8ef181c463de71b3bb5` | 12,698,078 | 3,294 | 66,653 | 3095.21 → 3105.96 s (10.75 s) | Raw `3`; unsupported `66 ff c8` (`DEC AX`) |
| 09 | `2b44e5f0109c14d5348c80a2428ae5fc019dde7c` | 12,876,659 | 3,315 | 91,093 | 3757.58 → 3768.71 s (11.13 s) | Raw `3`; guest system-call or MSR fault, RCX `0x1b` |

The [sample 08 build receipt](evidence/p0-physical-linux-20261217/first-physical/f889-build-receipt.json)
records the byte INC/DEC fix in a static AArch64 ELF of 926,152 bytes,
SHA256 `0f17ba97b20660586e00c3c26c243eb843a8e10f98505a7ac81987f504b1c1e0`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/f889-transfer-manifest.json)
matches its decoded hash on the physical host. The actual launch passes the
sample-07 failure and emits the **Linux 6.12.117-skrillex-p0 version banner**
in 151 bytes of guest serial. It then stops at RIP `ffffffff8105864e`,
`guest-bytes=66ffc8751b8a470584c0741466f705`. The pinned
[decode receipt](evidence/p0-physical-linux-20261217/first-physical/physical-s8-decode.json)
identifies `__srcu_read_unlock+0xe`, `dec ax`, in the 16-bit SRCU nesting path.
The [sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-08.tgz)
and [index](evidence/p0-physical-linux-20261217/first-physical/sample-08-index.json)
preserve the complete command, status, logs and exact
[launch08.sh](evidence/p0-physical-linux-20261217/first-physical/launch08.sh).

The [sample 09 build receipt](evidence/p0-physical-linux-20261217/first-physical/word-build-receipt.json)
records the subsequent word INC/DEC fix: another 926,152-byte static ELF,
SHA256 `bbfa52805805e558e8ca84ead3ae4dfd3acbfb129a858e80b0aa966030f3fa52`.
The [successful transfer](evidence/p0-physical-linux-20261217/first-physical/word-transfer-manifest.json)
is independently bound by the host-printed wire and decoded binary hashes.
Its 855 bytes of guest serial now include the Linux version, actual guest
command line, E820 RAM map, legacy early console, NX protection, APIC static
calls and PAT configuration messages. The complete log also retains the
unknown CPU vendor warning. This advances beyond the sample-08 `DEC AX` stop.
The sample-09 boundary is reported exactly as
`stop=guest system call or MSR fault`, RIP `ffffffff816cca95`, opcode `0x0f`,
RCX `0x1b`. The runner record alone does not establish additional instruction
bytes or the underlying MSR fault cause. Subsequent exact attribution and
the next physical iteration are recorded below; this result is not classified
as successful guest `/init` or a shell.
The [sample 09 archive](evidence/p0-physical-linux-20261217/first-physical/sample-09.tgz),
[index](evidence/p0-physical-linux-20261217/first-physical/sample-09-index.json)
and exact [launch09.sh](evidence/p0-physical-linux-20261217/first-physical/launch09.sh)
preserve its actual execution configuration and result.

Before sample 09, the first `cab492-word-v1` transfer receiver ended at its
timeout with raw status 143 and **zero received bytes**, SHA256
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
Root reported that data had not yet been queued; the cumulative transcript
shows the zero-byte file and restored host prompt. The replacement transfer
uses fresh `cab492-word-v2` paths and succeeds with 553,023 wire bytes,
SHA256 `5dba7b7545439e967b211dfa1b7505aee3f5c106de56527fa0ab997ef379fe24`.
This timeout is a transport event, not an additional guest run or guest boot
failure. The later script's three input hashes are checked before its one
actual launch. All build-time `physical_execution=false` fields stay unchanged
in their original receipts; physical results are recorded separately here.

**S8–S9 prove physical guest kernel output and progress past the two repaired
instruction boundaries. Guest `/init`, bidirectional guest-shell interaction,
Ubuntu cold-boot completion and direct bare-metal admission remain unverified.**

### Sample 10: APIC MSR progress, then byte-register NEG

The subsequent [sample-09 decode receipt](evidence/p0-physical-linux-20261217/first-physical/physical-s9-decode.json)
matches its RIP against the same pinned `vmlinux`: `check_x2apic+0x5`, bytes
`0f 32`, `RDMSR IA32_APIC_BASE` with ECX `0x1b`. This is additional source
attribution; it does not change the original sample-09 runtime record.

Sample 10 uses the reviewed APIC-base implementation from Skrillex
`c2c98e2b7d0ba53b1006cce78bd037617da3ca23`. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/apic-build-receipt.json)
records a static AArch64 ELF of 926,768 bytes, SHA256
`161c6495b655e98ba56b01036d3ccd7cbcbcee05dbd4fc3cea61445d9b4c140c`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/apic-transfer-manifest.json)
matches the wire and decoded ELF identities printed by the physical host.
The minimal kernel, guest initramfs, legacy 128 MiB memory, FIFO and existing
600-second / 3.2-billion-instruction / 440,000-call limits stay the same.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 10, APIC-base fix | 20,384,135 | 4,519 | 602,239 | 4461.58 → 4479.57 s (17.99 s) | Raw `3`; unsupported `NEG R12B` |

This run passes the former MSR boundary. Its 2,373-byte guest serial reaches
RAMDISK placement, memory zones, the guest APIC disable/noop-routing messages,
CPU topology, `refined-jiffies`, dentry/inode cache and SLUB initialization.
The exact new stop is RIP `ffffffff8103e63b`, opcode `0x41`,
`guest-bytes=41f6dc488b3d1b827000bec00c0000`. The
[pinned decode receipt](evidence/p0-physical-linux-20261217/first-physical/physical-s10-decode.json)
identifies `alloc_workqueue+0x29b`, `41 f6 dc`, `NEG R12B`. The value of R12B
was not captured. The [complete sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-10.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-10-index.json)
and [launch10.sh](evidence/p0-physical-linux-20261217/first-physical/launch10.sh)
preserve the actual command, full logs, counters, raw status and uptime.
Guest `/init` and an interactive guest shell remain unverified. The next
reviewed source fix is `cfae3186a2768109fdb0f4cf3ca0873b4926c2ce`;
its distinct physical outcome is recorded in sample 11 below.

The [failed import preflight](evidence/p0-physical-linux-20261217/first-physical/apic-import-preflight-failed.json)
is retained separately. It records Git `cat-file -t` failing with status 128
for the intended source object before compilation. Root traced the preceding
import to a requested branch ref when the bundle exposed only `HEAD`, then
imported that `HEAD` and used a fresh build directory. The successful compiler
run and subsequent single physical sample have their own receipts above.
The preflight is neither a compiler failure nor an additional guest run.
No new SD write, common firmware replacement, or working-slot change belongs
to this iteration.

### Sample 11: NEG fixed, then a guest trampoline panic

Sample 11 runs the reviewed byte-register NEG fix from Skrillex
`cfae3186a2768109fdb0f4cf3ca0873b4926c2ce`. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/neg-build-receipt.json)
records a static AArch64 ELF of 926,768 bytes, SHA256
`328c926a13557e0dd34a31673ab1d095b4f1d265dbb52d439101930053a57417`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/neg-transfer-manifest.json)
matches the wire and decoded ELF hashes printed by the physical host. The
minimal kernel, guest initramfs, legacy 128 MiB memory, FIFO input, command
line and execution budgets remain unchanged. The exact
[launch11.sh](evidence/p0-physical-linux-20261217/first-physical/launch11.sh)
is retained with the [complete sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-11.tgz)
and [member index](evidence/p0-physical-linux-20261217/first-physical/sample-11-index.json).

| Sample | Last printed retired | Last printed calls | Last printed native syncs | Host uptime interval | Actual outcome |
|---|---:|---:|---:|---|---|
| 11, byte-register NEG fix | 116,162,062 | 16,288 | 7,040,000 | 4921.24 → 5016.08 s (94.84 s) | Guest trampoline panic; targeted operator TERM, raw `143` |

The guest passes the earlier `NEG R12B` boundary. Its 3,589-byte serial log
advances through IRQ/PIC setup, legacy `ttyS0` registration, delay-loop
calibration, CPU/FPU setup, PID and mount caches. It then prints
`Kernel panic - not syncing: Real mode trampoline was not allocated`.
The same log reserves the entire first MiB in E820 and earlier prints
`No sub-1M memory is available for the trampoline`. This is a guest-kernel
panic in the legacy layout; it is not another unsupported-instruction stop.

After observing the panic, root confirmed PID 694, its executable
`/run/p0/ld16-neg-cfae`, and `/proc` start time 492124 before sending TERM to
that process. The archive's `sample-11/operator-stop.txt` records the reason
and uptime. The runner returned raw status 143 before the 600-second timeout.
The last reported RIP is `ffffffff81135b00`; the table contains last printed
counters, not exact totals at termination. No automatic retry belongs to this
sample. Guest `/init` and an interactive guest shell remain unverified.

Root's source review identified the existing supported profile16 layout as
providing usable low RAM. A subsequent bounded 1,536 MiB/profile16 attempt
uses the same runner, kernel, initramfs and command-line/call/instruction/time
budgets. Its completed result is recorded in sample 12 below. Do not select the
legacy128 layout silently for a future image after this observed panic, or
promote partial output from the later attempt to guest-shell success. No new
SD write, slot change or common-firmware replacement belongs to sample 11.

### Sample 12: profile16 reaches the user ELF entry

Sample 12 retains source `cfae3186`, runner SHA `328c926a...`, the minimal
kernel and guest initramfs from sample 11. Its exact
[launch12.sh](evidence/p0-physical-linux-20261217/first-physical/launch12.sh)
selects 1,536 MiB and `--profile16`. The guest command line, FIFO input,
600-second TERM/five-second kill budgets, 3.2-billion-instruction limit and
440,000-call limit remain unchanged. The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-12.tgz)
and [member index](evidence/p0-physical-linux-20261217/first-physical/sample-12-index.json)
preserve the actual command, full logs, uptime, PID and raw result.

This changes more than RAM size. The existing profile16 code uses three
512 MiB banks, its low-RAM/boot-state layout, the 8:1 CPU-to-device clock and
canonical-pair execution. The pinned source paths are
[`replay_profile16.c`](https://github.com/Garyu-tt/skrillex/blob/cfae3186a2768109fdb0f4cf3ca0873b4926c2ce/tools/linux/replay_profile16.c),
[`replay_system.c`](https://github.com/Garyu-tt/skrillex/blob/cfae3186a2768109fdb0f4cf3ca0873b4926c2ce/tools/linux/replay_system.c)
and [`replay_clock.h`](https://github.com/Garyu-tt/skrillex/blob/cfae3186a2768109fdb0f4cf3ca0873b4926c2ce/tools/linux/replay_clock.h).
The guest's E820 output makes `0x0..0x9ffff` usable; its early memory-node
range begins at `0x1000`. It passes the earlier trampoline panic, although
the actual trampoline allocation address was not captured.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 12, same NEG-fixed runtime / profile16 | 121,284,085 | 29,264 | 13,407,424 | 5133.79 → 5293.50 s (159.71 s) | Raw `3`; unsupported `67 e8 bf 2a 00 00` at user ELF entry |

The 5,269-byte guest serial reports 1,531,484K/1,572,476K available memory,
devtmpfs, futex and RTC setup, initramfs unpacking, `ttyS0` registration,
freeing of init memory, and `Run /init as init process`. The runner then
stops at user RIP `0x004a659b`, with
`guest-bytes=67e8bf2a0000f4662e0f1f84000000`.

The [exact decode receipt](evidence/p0-physical-linux-20261217/first-physical/physical-s12-decode.json)
verifies the separate x86-64 BusyBox: 2,024,544 bytes, SHA256
`7ae95c260622412ceba6eb9f45d68f616cdc091a1d71d6c0a08b5875bb2c31dd`.
Its ELF entry is `0x4a6580`; the stop is entry + `0x1b`, an
address-size-prefixed relative CALL to `0x4a9060`, with return address
`0x4a65a1`. The executable is stripped. No libc routine name or linker origin
is inferred from that instruction.

These observations establish the kernel's init-exec message and execution
of the user ELF interpreter entry. They do not yet establish a marker from
the `/init` script body or an interactive guest command/response. The
machine-readable `guest_init_verified` and guest-shell fields remain false,
with separate true fields for the kernel message and user entry. The next
focused decoder fix has its own sample-13 receipts below.
This sample uses only existing RAM inputs; no new SD staging, working-slot
change or common-firmware replacement belongs to it.

### Sample 13: CALL passed, then a guest page fault in ELF BSS

Sample 13 runs the reviewed address-size-prefixed CALL fix from Skrillex
`a0a10b5bf6bcd3138bc64c3500aa3c5b2ca826be`. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/call67-build-receipt.json)
records a static AArch64 ELF of 926,768 bytes, SHA256
`35eab09496a4b22ccc19cf4c3cf5492be28ea27ecc1342aa8260f0f2eba69087`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/call67-transfer-manifest.json)
matches the wire and decoded ELF hashes printed by the physical host. The
diagnostic kernel, guest initramfs, profile16/1,536 MiB mode, FIFO, command
line and budgets stay unchanged.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 13, address-size CALL fix / profile16 | 121,284,100 | 29,264 | 13,407,432 | 5788.15 → 5949.53 s (161.38 s) | Raw `3`; guest page fault at RIP `0x4a9089`, memory `0x5f5f48` |

The CALL boundary is passed. The recorded retired count is 15 higher than
sample 12, and RIP has advanced into BusyBox startup. The guest serial is
byte-identical to sample 12: 5,269 bytes, ending with the kernel's init-exec
message. No init-script-body marker or guest command/response is present.

The [pinned BusyBox decode receipt](evidence/p0-physical-linux-20261217/first-physical/physical-s13-decode.json)
identifies `48 89 3d b8 ce 14 00`, an eight-byte
`MOV [RIP+0x14ceb8],RDI` with effective address `0x5f5f48`. This address is
inside ELF `.bss` (`0x5eeda0..0x5f61c8`, exclusive end), in a read/write
load segment, and outside GNU RELRO. Those are ELF metadata and instruction
facts; they do not prove the live guest page-table state. The cause of the
stopped fault and its delivery state require the next focused diagnostic.
A possible cause in that receipt remains a hypothesis, not a confirmed fix.

The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-13.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-13-index.json)
and [launch13.sh](evidence/p0-physical-linux-20261217/first-physical/launch13.sh)
preserve the actual command, full logs, counters, uptime and status. Root
also reported a client-side evidence-export parser error before any artifact
was written: a trailing LF in outer base64 transport text was rejected.
Trimming only that transport text allowed decoding, after which all raw file
sizes and hashes matched the export manifest. The archived bytes were not
normalized. This was neither a guest failure nor another guest launch.

No new SD write, common firmware change or working-slot operation belongs to
sample 13. Guest init-script body, interactive x86-64 shell, primary Ubuntu
boot completion and the separate direct bare-metal path remain unverified.

### Sample 14: capture the stale page-fault handler state

Sample 14 uses diagnostics-only Skrillex source
`5128110fb3f3d89f1292a52490ea6da342bff2ef`. The
[static AArch64 build receipt](evidence/p0-physical-linux-20261217/first-physical/pfdiag-build-receipt.json)
records 926,768 bytes, SHA256
`da4c26ab0969e169c57b18bfcce5705596e8882885d1480679f8dc40581aa8b8`.
The same minimal kernel, initramfs, profile16/1,536 MiB, FIFO and fixed budgets
remain in place. This run reproduces sample 13's RIP, counters and guest serial
without introducing a compatibility fix.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 14, fault-state diagnostics | 121,284,100 | 29,264 | 13,407,432 | 6543.13 → 6706.88 s (163.75 s) | Raw `3`; user-write page fault at `0x4a9089` / `0x5f5f48` |

The [captured fault state](evidence/p0-physical-linux-20261217/first-physical/physical-s14-fault-state.json)
and [exact runner excerpt](evidence/p0-physical-linux-20261217/first-physical/physical-s14-fault.log)
record `CS=0x33`, `SS=0x2b`, `pf-active=1`, and the saved entry-stack frame
`0xfffffe0000002fd8`. The final slice reports one IRET. The access has valid
page-fault error `6`: a user write to a non-present page. WP and NX stay enabled.
This gives the previously missing delivery-state evidence; an ELF writable
segment alone was insufficient to diagnose sample 13.

The subsequent reviewed source analysis identified a stale internal PF-handler
latch: Linux had copied its return frame to the task stack, and a valid outer
IRET returned to CPL3 without matching the saved entry-stack frame address.
The fix is separately identified by source `8ccef3e3` and sample 15 below.
The earlier sample-13 hypothesis and diagnostic-only build receipt remain
unchanged. The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-14.tgz)
and [member index](evidence/p0-physical-linux-20261217/first-physical/sample-14-index.json)
preserve the underlying bytes and actual command.

### Sample 15: page-fault return fixed, then unsupported memory MOVD

Sample 15 executes reviewed source
`8ccef3e385d06526ba4d58b7fbf09d33cea7a596`. Its
[static AArch64 build receipt](evidence/p0-physical-linux-20261217/first-physical/pfreturn-build-receipt.json)
records 926,768 bytes, SHA256
`0aa70095c23a9ad7e3b0ad3b7a705005a3e119740a791bd3b509c8184ca70d27`.
The guest inputs, profile16, command line and limits are unchanged. The source
change retires the internal PF latch only after the existing successful
outer-return checks; it does not make the guest data page writable or disable
fault delivery, WP or NX.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 15, relocated outer-IRET fix | 121,308,081 | 29,270 | 13,415,840 | 6911.83 → 7074.13 s (162.30 s) | Raw `3`; unsupported memory MOVD at RIP `0x4a8045` |

The physical run passes the old BSS/PF boundary and retires 23,981 additional
guest instructions. The new capture reports
`guest-bytes=660f6e442464448b2dd6c914008b0d`; its first six bytes encode
`MOVD xmm0,dword [rsp+0x64]`. The saved runner memory field is retained as
`0x00007ffe16955ea0`; without a current RSP snapshot it is not asserted to
be this instruction's operand address. The focused MOVD compatibility work
is the next source task, not a result of this sample.

Guest serial remains exactly 5,269 bytes, SHA256
`dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`,
identical to samples 12–14 and ending with `Run /init as init process`.
The init interpreter is running, but there is still no init-script-body marker
or bidirectional guest-shell command/response. The
[complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-15.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-15-index.json),
and [launch script](evidence/p0-physical-linux-20261217/first-physical/launch15.sh)
record the actual single bounded attempt. Both runtime transfers were RAM-only;
no new SD write, common firmware change or working-slot operation belongs to
samples 14–15. Ubuntu-input cold boot and the independent bare-metal path
remain separate, unfinished milestones.

### Sample 16: MOVD passed, then unsupported F3 MOVQ load

The continuation on 18 December reuses the same physical RAM host. Its boot ID
still matches `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`; the captured mount list
contains rootfs, proc, sysfs, devtmpfs and configfs. No reboot, SD mount, v2 host
image deployment or slot update is part of this sample.

The [build receipt](evidence/p0-physical-linux-20261217/first-physical/sse16-build-receipt.json)
binds the actual runtime to local reviewed source
`b968aae95737ee6e4b2eea0c8d3a826513d2e1b6`, tree
`4644dd3d7d134a43effe4034482dbf9cc95439ee`: a static AArch64 ELF of 926,464 bytes,
SHA256 `a2f64b26fbcd22a49be45b2332ce6faf6afc955c349354bd66cd573fb452c611`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/sse16-transfer-manifest.json)
matches the wire hash and decoded-runtime hash printed by the Switch. The
guest kernel, initramfs, profile16 layout, command line, and execution limits
are unchanged from sample 15.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/sse16-github-publication.json)
records GitHub commit
[`e67a790f87ec889e8b3ef2ed926f8e681944cfe7`](https://github.com/Garyu-tt/skrillex/commit/e67a790f87ec889e8b3ef2ed926f8e681944cfe7).
Its complete tree and sole parent match the local reviewed commit; author,
committer and message metadata differ because the GitHub connector cannot set
all original metadata. The runtime build receipt remains on `b968aae`; it is
not relabelled as a new build from the published commit. The connector was used
after a stalled Git push was stopped. Three workflow runs on the published head succeeded,
as recorded in [the CI receipt](evidence/p0-physical-linux-20261217/first-physical/sse16-github-ci.json);
those workflow runs are separate from physical execution.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 16, diagnostic SSE data moves | 121,310,389 | 29,274 | 13,416,798 | 8341.65 → 8502.47 s (160.82 s) | Raw `3`; unsupported F3 MOVQ load at RIP `0x4a8585` |

The sample passes the captured memory-MOVD boundary, then retires 2,308 more
guest instructions than sample 15. The next bytes are
`f30f7e059bc4140031d2f30f7e0dc9`; the initial eight bytes encode
`MOVQ xmm0,qword [RIP+0x14c49b]`. The saved runner memory field
`0x5f4a64` is kept separately; it is not asserted to be this operand address.
The new stop drives the next focused source change, not a claim that the
remainder of SSE or BusyBox startup is complete.

Guest serial is still 5,269 bytes and exactly matches sample 15, ending with
`Run /init as init process`. There is no init-body marker, guest prompt,
guest `uname` response or interactive-shell acceptance. The
[complete sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-16.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-16-index.json),
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch16.sh)
preserve the actual attempt. The archive includes a directory and the input
FIFO metadata; validation reads only regular members and never extracts or
opens the FIFO.

#### Display transport and failed capture are distinct evidence

The host reports a 720×1280 `tegra_fb`, 32 bits per pixel, 2,880-byte stride,
active `tty1`, bound framebuffer console and backlight brightness 150.
A bounded host follower relays the actual guest serial log to `/dev/tty0`;
its captured stderr is empty. These facts alone do not prove the panel's
visible pixels. A `dd` attempt to read `/dev/fb0` returns `Operation not permitted`.
The subsequent gzip is a 20-byte empty stream, not a screenshot. The exact
`fb16-dd.log` is retained in the archive and the commands/results remain in
the cumulative serial capture.

The first archive command also fails because `tar -czf` cannot find `gzip`
in the restricted host PATH. The valid export uses an explicit BusyBox
tar-to-gzip pipeline and a fresh `sample-16-export1.tgz` path; the failed attempt
is retained, not counted as another guest boot. The valid 9,922-byte archive
has SHA256 `e1062d6104baa9d31b8101de1c94b29bbfce9a00f1da3f1e6eafa2cdf2591fd4`.

A separate [read-only fbdev helper](../tools/p0/fbdev_read.c) queries the mode
and attempts `mmap(PROT_READ, MAP_SHARED)` through `/dev/fb0`, with exclusive
output files, bounded visible rows, page-aligned framebuffer admission, and
layout rechecking. Its [source approval](evidence/p0-physical-linux-20261217/first-physical/fbdev-read-source-review.json)
is separate from the physical capture reported below. It changes no device
permissions, framebuffer state or VT,
and does not use `/dev/mem`. Neither helper preparation nor a memory capture
alone proves panel illumination or a guest shell.

### Sample 17: F3 MOVQ passed, then REX.W MOVQ from a register

The next reviewed runtime comes from local source
`c0dad320588feb8ad0da7548874ec7b2ea5f3cca`, tree
`9071a4318d97073df7cc5f7f1f66112b4de4f7fe`. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/movq17-build-receipt.json)
and [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/movq17-transfer-manifest.json)
identify the actual static AArch64 ELF: 926,464 bytes, SHA256
`8aafd31a9c3c6a25aeea39449609f8c0cb6f6cc63760df25b2e603dee6e5f206`.
It uses the same guest kernel, initramfs, profile16, FIFO stdin and execution
limits on the existing RAM host.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/movq17-github-publication.json)
maps that local commit to
[`db80144d491ccd9e03de6dd836409e915a1eed57`](https://github.com/Garyu-tt/skrillex/commit/db80144d491ccd9e03de6dd836409e915a1eed57),
with the exact same complete tree. The local parent `b968aae` and remote
parent `e67a790` also share their complete tree; the commit IDs and metadata
remain distinct. All ten changed blob identities and the expected-head
update/readback are recorded. The unchanged local build receipt is the source
identity for this physical runtime. The [CI receipt](evidence/p0-physical-linux-20261217/first-physical/movq17-github-ci.json)
records three successful workflow runs on the published head, without claiming
physical success from those workflow runs.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 17, F3 MOVQ/PAND continuation | 121,342,117 | 29,277 | 13,428,394 | 8851.97 → 9013.06 s (161.09 s) | Raw `3`; unsupported REX.W MOVQ at RIP `0x4d9897` |

The run passes the prior F3 MOVQ-memory load and advances by 31,728 retired
instructions, three calls and 11,596 native syncs. Its next captured bytes are
`66480f6ec0488d05adb01100660f6c`; the first five encode `MOVQ xmm0,rax`.
The runner memory field `0x7ffe16955f68` is retained as a diagnostic field,
not an operand of this register instruction. This new boundary is the next
focused decoder task.

Guest serial is again exactly 5,269 bytes, SHA256
`dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`,
identical to sample 16 and ending with `Run /init as init process`.
The init-body marker, guest prompt, interactive command/response and guest
`uname -m` are still absent. The [archive](evidence/p0-physical-linux-20261217/first-physical/sample-17.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-17-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch17.sh)
preserve this single attempt. The input FIFO is indexed as metadata only and
has not been extracted or opened during evidence validation.

#### First successful framebuffer memory read: all pixels zero

The reviewed fbdev helper was built and transferred separately. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/fbdev-build-receipt.json)
and [command record](evidence/p0-physical-linux-20261217/first-physical/fbdev-build-command.json)
bind source SHA256 `4ea0f1352c6cbadb2dec6925b566694da5504ef03dab7c88d96b46109cc58ed2`
to the 710,608-byte static executable, SHA256
`21d4270ba0ad2f9013f6aa2fe6b13228d3d1f14549cd35f1d414386e1c542fa8`.
The [transfer receipt](evidence/p0-physical-linux-20261217/first-physical/fbdev-transfer-manifest.json)
and cumulative host transcript retain the transferred and decoded identities.
Historical `physical_execution=false` fields in build and transfer receipts
keep their original scope; the capture is separate physical evidence.

During sample 17, the helper successfully mapped `/dev/fb0` read-only and
copied 3,686,400 visible pixel bytes at host monotonic time
8959.177137727–8959.185450748. Before/after layout matched: 720×1280,
32 bits per pixel, 2,880-byte stride, zero offsets, and a 4,194,304-byte
allocation. The [raw capture archive](evidence/p0-physical-linux-20261217/first-physical/fb17-progress.tgz)
and [index with metadata](evidence/p0-physical-linux-20261217/first-physical/fb17-progress-index.json)
show that **every pixel byte is zero**, with pixel SHA256
`0c660f2bd3eff3150dd0040789abe2291613b9af319df870203d4f77a4913a5f`.
This establishes a working read-only framebuffer capture path, but contains
no guest text and is not successful display acceptance.

The later host transcript contains guest text read from `/dev/vcs1` and
reports both `/sys/class/graphics/fb0/state` and `fb1/state` as `1`.
Terminal text, framebuffer bytes and actual panel illumination are separate
observations. The state interpretation and any supported resume/unblank
attempt require their own later result; no such action is asserted here.
The [VT diagnostic helper](../tools/p0/vt_state.c) has separate
[source approval](evidence/p0-physical-linux-20261217/first-physical/vt-state-source-review.json)
and defaults to GET-only queries. Its guarded `--unblank-text` operation is an
explicit optional action, not part of this sample or capture.

### Display follow-up after S17: resumed framebuffer contains guest text

After the all-zero capture, root used the existing framebuffer state interface
to change only `/sys/class/graphics/fb0/state` from the observed `1` to `0`,
verified the new state, and relayed the unchanged `sample-17/serial.log` to
`/dev/tty0`. The VT helper was not executed. This happened before sample 18;
the `fb18-resume` filename prefix does not make the captured text an S18 result.
The exact command and returned state `1`, then `0`, appear under
`__P0_FB_RESUME_BEGIN__` in the later
[cumulative S18 transcript](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-18.serial).

The independent [primary-source review](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-source-review.json)
identified `1` as suspended and `0` as running in the public Switch L4T 4.9
implementation, with the sysfs store calling `fb_set_suspend()` and the resume
event repainting the current console. Those retrieved public source hashes
are recorded with the explicit limit that they do not reconstruct the exact
live `#139` binary.

The same reviewed read-only helper then captured the same 720×1280 layout at
host monotonic time 9366.344732780–9366.391068509. Of the 3,686,400 pixel bytes,
193,518 are nonzero. The exact pixel SHA256 is
`fcc146fba14ffb9314b19a87688334c957cff13b90f1bca929280f06e693a5de`.
The [accepted archive](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-exact.tgz),
[member index and capture metadata](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-index.json)
and [verification receipt](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-verification.json)
bind that memory read to the exported bytes.

The derived image below interprets the raw BGRA channels as RGB and rotates
270 degrees for readable orientation. It contains actual S17 guest kernel
output through `Run /init as init process`. Its final two `fbmem` lines are
ARM host diagnostics emitted by the framebuffer query, not guest output.

![Switch framebuffer capture containing S17 guest kernel text](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-landscape.png)

This verifies the guest serial-to-host-fbcon route into readable Switch
framebuffer pixels. It does not show the init-script body, a guest prompt or
an x86-64 `uname` response. The memory capture also does not independently
measure panel illumination or constitute an optical observation of the device.

The first whole-archive serial export lost 500 base64 characters. Its decoded
45,577-byte [corrupt archive](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-corrupt-singlepass.tgz)
failed the source SHA and gzip CRC checks; the original
[single-pass transcript](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-export.serial)
is retained. It is not accepted image evidence. Re-exporting the same source
archive in six bounded chunks produced the exact 45,952 bytes and SHA256
`7b666618948b7bdd32745e1e1b0ef8a1921fdb0398f6117311d3b8fab9740e3a`;
the [chunk transcript](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-parts.serial)
is preserved separately. There was one source capture, not two framebuffer
or guest execution results.
An [independent evidence review](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-evidence-review.json)
reconstructed all six chunks, checked the archive/member hashes and exact PNG
conversion, confirmed the corrupt export's deletion and CRC failure, and
matched the resume command/result to the cumulative S18 transcript.

### Sample 18: REX.W MOVQ passed, then MOVDQU memory load

This run uses reviewed local source
`eba785875afb57064d783cdf68e71c665fe5fabc`, tree
`eb8f9178edea807581c9ddcd3029dbe142b275ea`. The
[build receipt](evidence/p0-physical-linux-20261217/first-physical/pointer18-build-receipt.json)
identifies a 926,440-byte static AArch64 runner, SHA256
`d1ba9f0f19965642b1efa8aa4b6f9170007626094a98acb5198cd7c93c9fc49b`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/pointer18-transfer-manifest.json)
and raw host hash checks bind that executable to this single physical launch.
The kernel, initramfs, profile16 layout, FIFO and execution limits are unchanged.

Its [GitHub publication receipt](evidence/p0-physical-linux-20261217/first-physical/pointer18-github-publication.json)
records metadata variant
[`749d920c4bfa0e31d753690c4d018bd2707f7feb`](https://github.com/Garyu-tt/skrillex/commit/749d920c4bfa0e31d753690c4d018bd2707f7feb),
whose complete tree matches the reviewed local source. Its parent `db80144`
maps to local parent `c0dad32`, with identical parent trees. The build remains
attributed to `eba7858`; the publication mapping does not relabel the runtime.
The [CI receipt](evidence/p0-physical-linux-20261217/first-physical/pointer18-github-ci.json)
records three successful workflow runs on that published head.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 18, pointer-list SSE continuation | 121,342,174 | 29,277 | 13,428,403 | 9486.92 → 9651.81 s (164.89 s) | Raw `3`; unsupported MOVDQU at RIP `0x4a9292` |

The physical run advances 57 guest instructions and nine native syncs past
S17, with the same call count. The captured bytes
`f30f6f4020488b403048031348891d` start with the five-byte instruction
`MOVDQU xmm0,xmmword [RAX+0x20]`. The saved runner memory field is `0x4001d8`
and RCX is `0xb`; RAX was not captured, so the memory field is not presented
as the effective address of this load.

The complete 5,269-byte guest serial log remains byte-identical to S17, with
SHA256 `dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`.
It ends with the kernel's `Run /init as init process` message. The init-body
marker, guest prompt, interactive command/response and `uname -m` response
have not appeared. Preserve this distinction when extending the decoder.

The [sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-18.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-18-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch18.sh)
retain the result and regular-file hashes; the input FIFO is metadata only.
The cumulative transcript also records the same host boot ID, framebuffer
state `0`, backlight `actual_brightness=150` and `bl_power=0` at host uptime
9637.23. These are state readings during S18, while the image above remains
a capture of S17 output before S18. No reboot, SD write or slot change is
part of this continuation.

### Sample 19: MOVDQU passed with corrected staging, then PUNPCKLBW

This runtime is built from reviewed local source
`50553085575da5f8faff2bdaec6d87030d1ad785`, tree
`38173813966b4590f5e66698d4a90f65278c751b`. Its
[build receipt](evidence/p0-physical-linux-20261217/first-physical/movdqu19-build-receipt.json)
identifies the 926,440-byte static AArch64 ELF, SHA256
`87513d4499841ec3ca9f8ab84b6f45be55893201bd83924e542a81773fdec1fd`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/movdqu19-transfer-manifest.json),
exact launcher and physical driver hash checks bind that executable to S19.
Guest inputs, profile16, FIFO and limits are unchanged; no guest commands
have been sent.

The [source note](https://github.com/Garyu-tt/skrillex/blob/d882085821e269f95e8960560a6faedeacc951d4/docs/evidence/p0-physical-linux-shell-20261217/s18-movdqu/README.md)
records both the exact MOVDQU memory-load support and a bounds defect found
during independent review. `DataStage.bytes` previously held only ten bytes,
while 128-bit SSE transfers require sixteen. Structure padding did not make
access beyond the C array valid. The new runtime uses a separate 16-byte
scratch capacity, compile-time descriptor/XMM capacity assertions, and copy
width derived from the XMM object size. Descriptor transfers remain exactly
ten bytes. The earlier physical logs are retained unchanged as observations
of actual execution; they do not prove complete SSE correctness or erase this
newly identified defect in the predecessor staging path.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/movdqu19-github-publication.json)
maps local `5055308` to
[`d882085821e269f95e8960560a6faedeacc951d4`](https://github.com/Garyu-tt/skrillex/commit/d882085821e269f95e8960560a6faedeacc951d4),
with identical complete trees and equivalent parent trees (`eba7858` locally,
`749d920` remotely). Build provenance remains on the original local commit.
The [CI receipt](evidence/p0-physical-linux-20261217/first-physical/movdqu19-github-ci.json)
records three successful workflow runs on the published head, separately
from this physical result.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 19, MOVDQU and staging-capacity correction | 121,354,899 | 29,279 | 13,433,309 | 10024.20 → 10189.36 s (165.16 s) | Raw `3`; unsupported PUNPCKLBW at RIP `0x4189a7` |

The run passes the preceding MOVDQU load and advances 12,725 retirements,
two calls and 4,906 native syncs beyond S18. The captured bytes
`660f60c0660f61c0660f70c0004883` start with `PUNPCKLBW xmm0,xmm0`.
The following complete encodings are `PUNPCKLWD xmm0,xmm0` and
`PSHUFD xmm0,xmm0,0`; their presence in the captured byte window does not
mean they executed. The runner memory field `0x7ffe16955f38`, port field
`0x21` and RCX `0x5ea920` remain diagnostic fields, not operands of the
stopping register instruction.

Guest serial remains the same 5,269 bytes and SHA256
`dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`,
ending with `Run /init as init process`. No init-body marker, guest prompt,
interactive input/response or `uname -m` response has appeared. There is no
new framebuffer capture attributed to S19; the verified image above remains
S17 output captured before S18.

The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-19.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-19-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch19.sh)
preserve the single actual run. Regular members were read and hashed without
extracting the recorded directory or input FIFO. The cumulative capture is
an exact extension of S18. The next focused task is the observed byte-broadcast
sequence, followed by another bounded physical attempt on the same RAM host.

### Sample 20: byte broadcast passed, then MOVDQA, with final registers

Two reviewed source changes precede this physical run. The core change
`e7623b604602bcb67b2d10eb7779ef5e998bdc6a` adds the observed byte/word unpack
and dword shuffle, plus neighboring reverse MOVQ-to-GPR and aligned MOVAPS
store paths in the pinned routine. The following telemetry commit
`a11e65a796d6bb9cdf03314fb021ef196047ebff` adds all 16 final architectural
registers to diagnostic stderr when the stop is not a runner accounting fault.
It changes `tools/linux/replay.c`; the dump belongs to `runner.log`.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/memset20-github-publication.json)
keeps both source steps and their complete trees distinct:

| Source step | Local commit | Published metadata variant | Identical tree |
|---|---|---|---|
| Core instruction support | `e7623b60` | [`9cc20b20`](https://github.com/Garyu-tt/skrillex/commit/9cc20b20a062056dcccde6d4183994cb49cd0173) | `b0794faf44f6355c5a70f8957d5f3bd852a28442` |
| Combined core and telemetry | `a11e65a7` | [`88b11671`](https://github.com/Garyu-tt/skrillex/commit/88b11671c3a8325f2c3090adef32970ba4ecf385) | `3a55fd4b63dd731daa59743aa969929bb1d3b68f` |

The actual [build receipt](evidence/p0-physical-linux-20261217/first-physical/memset20-build-receipt.json)
is for the combined local commit `a11e65a7`, not the core commit alone. Its
static AArch64 executable is 926,640 bytes, SHA256
`8eabe7ded1f9225c45d5507dc7e9efcc8540ec4a436484730e6509f161d5b094`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/memset20-transfer-manifest.json),
launcher digest and physical driver hash checks bind that executable to S20.
The [CI receipt](evidence/p0-physical-linux-20261217/first-physical/memset20-github-ci.json)
records three successful workflow runs on the published combined head.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 20, byte broadcast plus final-register telemetry | 121,356,773 | 29,283 | 13,434,112 | 10829.24 → 10993.47 s (164.23 s) | Raw `3`; unsupported MOVDQA at RIP `0x47b99f` |

The run passes the preceding boundary and advances 1,874 retired instructions,
four calls and 803 native syncs beyond S19. The captured bytes
`660f6f05096f12004889d048c1e004` begin with the eight-byte
`MOVDQA xmm0,xmmword [RIP+0x126f09]`. The saved runner memory field
`0x5ee608` is separate and is not asserted to be this operand address.
Four `guest-gpr` lines record all 16 registers, including RAX `0`,
RCX `0x5eee70`, RDI `0x5edfe0` and RSP `0x7ffe16955f00`; the complete
values are retained in the raw log and machine-readable summary.

The kernel, initramfs, profile16, FIFO and limits remain unchanged. The guest
UART log remains the same 5,269 bytes and SHA256
`dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`,
ending at `Run /init as init process`. Final-register telemetry is diagnostic
output, not additional guest serial text or proof of the init-script body.
There is still no init-body marker, guest prompt, interactive command/response
or `uname -m` response, and no new framebuffer image is attributed to S20.

The [sample archive](evidence/p0-physical-linux-20261217/first-physical/sample-20.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-20-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch20.sh)
preserve the actual run; the FIFO remains metadata only. The cumulative
capture extends S19 byte for byte. Continue with the aligned MOVDQA-load
boundary on the same physical RAM host.

### Sample 21: MOVDQA passed, then MOVUPS load with actual RDX 64

This run uses reviewed local source
`e4d1e19e37df77f501d615cb795ee9dd4d0c847a`, tree
`7b8b79fccba415ee0175eaa6ccc8718739d3b374`, adding the observed aligned
MOVDQA memory load and retaining the final-register telemetry. The
[build receipt](evidence/p0-physical-linux-20261217/first-physical/movdqa21-build-receipt.json)
identifies a 926,640-byte static AArch64 ELF, SHA256
`df83d119a90cac73fef6417ce0e3ecbafb776ef55dc25616c3d92cd17a2ed661`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/movdqa21-transfer-manifest.json),
exact launcher and physical driver hash checks bind that executable to S21.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/movdqa21-github-publication.json)
maps local `e4d1e19` to published
[`be6c5cb8d427d962721b772f6e8e3d75f9307afe`](https://github.com/Garyu-tt/skrillex/commit/be6c5cb8d427d962721b772f6e8e3d75f9307afe),
with identical complete trees and equivalent parent trees. Build provenance
remains on the original local commit. The [CI receipt](evidence/p0-physical-linux-20261217/first-physical/movdqa21-github-ci.json)
records three successful workflow runs on the published head.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 21, aligned MOVDQA-load continuation | 121,362,601 | 29,283 | 13,436,233 | 11503.56 → 11667.16 s (163.60 s) | Raw `3`; unsupported MOVUPS load at RIP `0x41619d` |

The run passes the preceding MOVDQA boundary and advances 5,828 retired
instructions and 2,121 native syncs, with the same call count as S20. The next
captured bytes are `0f10064883fa200f87e30000000f10`; the first three encode
`MOVUPS xmm0,xmmword [RSI]`. Final-register telemetry now supplies actual
RSI `0x5e5660`, RDI `0x38661378` and RDX `0x40` (64), rather than requiring
another physical run to recover the argument. All 16 GPRs are retained in the
raw log and machine-readable summary. The saved runner memory field
`0x5ecf08` is distinct from the captured RSI operand address.

The guest kernel, initramfs, profile16, FIFO and limits remain unchanged,
and no guest commands have been sent. The UART log is still exactly 5,269
bytes, SHA256 `dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`,
ending with `Run /init as init process`. No init-body marker, guest prompt,
interactive input/response or `uname -m` response has appeared. There is no
new framebuffer capture attributed to this run.

The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-21.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-21-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch21.sh)
retain the single physical attempt. Validation reads regular members only;
the recorded input FIFO is never extracted or opened. The cumulative
transcript exactly extends S20. The next focused decoder task is this MOVUPS
load and the pinned copy path selected by the actual register state.

### Sample 22: MOVUPS copy passed, then PXOR

This run uses reviewed local source
`84663f7f7035756de939ad434261ad41e9c4d1b2`, tree
`36fea7728180f42bd7913725c7e890fb2a60b83c`. The
[build receipt](evidence/p0-physical-linux-20261217/first-physical/movups22-build-receipt.json)
identifies the 926,640-byte static AArch64 ELF, SHA256
`f3362340bf9be64ffd5fe11ee5022e4297b22cfd03f112dc2884d24b04b253f6`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/movups22-transfer-manifest.json),
launcher digest and physical driver hash checks bind that executable to S22.
The guest inputs, profile16, FIFO and bounds remain unchanged.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/movups22-github-publication.json)
maps the local build source to
[`3e7d245202519301f52ce7afd84c448d8d6208e6`](https://github.com/Garyu-tt/skrillex/commit/3e7d245202519301f52ce7afd84c448d8d6208e6),
with identical complete trees and equivalent parent trees. The
[CI receipt](evidence/p0-physical-linux-20261217/first-physical/movups22-github-ci.json)
records three successful workflow runs on that published head. Neither
publication nor CI changes the local runtime source attribution.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 22, MOVUPS-load and pinned copy continuation | 121,391,020 | 29,287 | 13,446,911 | 12189.57 → 12355.88 s (166.31 s) | Raw `3`; unsupported PXOR at RIP `0x4bd2b0` |

The run passes the preceding MOVUPS load and actual 64-byte copy path,
advancing 28,419 retired instructions, four calls and 10,678 native syncs.
The captured bytes `660fefc0660fefc9660fefd2660fef` begin with
`PXOR xmm0,xmm0`; the following complete encodings zero XMM1 and XMM2.
Those neighboring bytes are source context, not a claim that the instructions
retired. The runner memory field `0x5ecf00` is a separate diagnostic value,
not an operand of the stopping register instruction.

All 16 final GPRs remain captured, including RAX `0xb`, RCX `0`, RDX `1`,
RSI/RDI/R14 `0x5bd759` and RSP `0x7ffe16955e88`. Guest UART remains exactly
5,269 bytes, SHA256 `dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`,
ending with `Run /init as init process`. No init-body marker, guest prompt,
guest input/response or `uname -m` response has appeared. There is no new
framebuffer capture attributed to this run.

The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-22.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-22-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch22.sh)
retain one physical attempt. The FIFO is metadata only; the cumulative raw
transcript exactly extends S21. Sample 23 records the focused PXOR and pinned
string-length continuation below.

### Sample 23: first-block strlen passed, then MOVLPD

This run uses reviewed local source
`1cebe8407e3f1204cdeeb6f814ac36cb652c5bdc`, tree
`d81c4ca799a0e8ee8f57cfabebccc126f4b9ec89`. It adds the register PXOR,
PCMPEQB and PMOVMSKB forms used by the observed first-block string-length
path. The [build receipt](evidence/p0-physical-linux-20261217/first-physical/strlen23-build-receipt.json)
identifies the 926,728-byte static AArch64 ELF, SHA256
`6363852dd9f377b5f6864920c4c2744f2c8b8e99108b274ea47ce6ba68aeb475`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/strlen23-transfer-manifest.json),
launcher digest and actual driver hash checks bind that executable to S23.
The guest inputs, profile16, FIFO and runtime bounds remain unchanged.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/strlen23-github-publication.json)
maps the local build source to
[`f0ddc9721c5a92a1ce94bb94e894414b0d53b878`](https://github.com/Garyu-tt/skrillex/commit/f0ddc9721c5a92a1ce94bb94e894414b0d53b878),
with identical complete trees and equivalent parent trees. The
[CI receipt](evidence/p0-physical-linux-20261217/first-physical/strlen23-github-ci.json)
records three successful workflow runs on that published head. Build and
physical execution retain their original local source identity.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 23, first-block strlen continuation | 121,403,310 | 29,288 | 13,450,508 | 13043.37 → 13210.10 s (166.73 s) | Raw `3`; unsupported MOVLPD at RIP `0x4b9fe6` |

The run passes the preceding PXOR and pinned string-length path, advancing
12,290 retired instructions, one call and 3,597 native syncs. Captured bytes
`660f120f660f1216660f164f08660f` begin with
`MOVLPD xmm1,QWORD PTR [rdi]`. Final RDI is `0x7f2cb8e88341`; RCX is `5`,
RDX is `0xc`, RSI is `0x5be945`, and all 16 GPRs are preserved. The runner's
memory field `0x5ecdf0` is separate from this effective operand address.
No dynamic operand bytes were captured. Adjacent MOVLPD/MOVHPD encodings
identify the next instruction context without claiming their execution.

Guest UART remains the same 5,269 bytes through `Run /init as init process`.
No init-body marker, guest prompt, guest input/response or `uname -m` response
has appeared, and no new framebuffer capture belongs to this run. The
[complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-23.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-23-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch23.sh)
retain one physical attempt; the FIFO remains metadata only. The cumulative
raw transcript exactly extends S22. Continue from the observed MOVLPD load
and the pinned reachable path while retaining the current RAM host.

### Sample 24: MOVLPD continuation passed, then register MOVDQA

This run uses combined reviewed source
`abc756f2642b9b17833f42e026b79b2e00593091`, tree
`0d8051859c6d4eace60b63ff3eb587da2338bd78`. Core commit `54d14328` adds
the observed MOVLPD/MOVHPD loads, register PSUBB and immediate PSLLDQ forms.
The combined commit also preserves the independently reviewed operand
telemetry originally authored at `6412cfb6`. Its `tools/linux/replay.c` is
byte-identical to that reviewed source, SHA256
`cc7d148eed171c03805227bf9a4d59d143c5c81c6a9057eadeb0e7ace31b5883`;
the [local validation receipt](evidence/p0-physical-linux-20261217/first-physical/operands24-local-validation.json)
retains the original source scope. This telemetry reports bounded data after
a stop; it is separate from guest UART.

The [build receipt](evidence/p0-physical-linux-20261217/first-physical/movlpd24-build-receipt.json)
identifies the 926,936-byte static AArch64 ELF, SHA256
`b41205a5cddc27ec701c6d7894bfb0625c84474b66572090c4b74996d68c1d4c`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/movlpd24-transfer-manifest.json),
launcher digest and actual driver hash checks bind that executable to S24.
The pinned guest inputs, profile16, FIFO and runtime bounds remain unchanged.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/movlpd24-github-publication.json)
retains the ordered core and combined commit mappings:

| Local source | Published metadata variant | Identical tree |
|---|---|---|
| `54d14328` core | [`52a55400`](https://github.com/Garyu-tt/skrillex/commit/52a554003120978a2f559b084b7ddc420cebbd5e) | `6db0beb1ac020663aefa83e33456b0b2637a9f35` |
| `abc756f2` combined runtime | [`ccc5b70a`](https://github.com/Garyu-tt/skrillex/commit/ccc5b70a72f4d97e9da946ffca156584ee4ceb39) | `0d8051859c6d4eace60b63ff3eb587da2338bd78` |

Both complete trees and their ordered parent relationships were verified.
The [CI receipt](evidence/p0-physical-linux-20261217/first-physical/movlpd24-github-ci.json)
records three successful workflow runs on the combined published head;
runtime attribution stays with local `abc756f2`.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 24, initial strcmp continuation plus operand telemetry | 121,404,351 | 29,288 | 13,450,835 | 13908.39 → 14073.80 s (165.41 s) | Raw `3`; unsupported register MOVDQA at RIP `0x4ba8f4` |

The run advances 1,041 retirements and 327 native syncs beyond S23, with the
same call count. Captured bytes `660f6fe2660f73db07660f73fa0966` begin with
`MOVDQA xmm4,xmm2`; the neighboring PSRLDQ/PSLLDQ encodings are context,
not execution claims. The runner memory field `0x7f2cb8e88340` is separate
from this register instruction. Final RCX is `0x10`, RDX is zero, RSI is
`0x5be960` and RDI is `0x7f2cb8e88330`. All 16 GPRs are preserved.

The new post-stop telemetry captures 64 bytes at each final RSI/RDI address.
Those exact windows contain portions of vDSO symbol-name strings and are
retained in runner.log and the machine-readable observation. They enable
the next focused path analysis without assuming contents of dynamic memory.
The separate reference run matches both windows byte-for-byte, as well as
the stop, GPRs, instruction window and unchanged 5,269-byte guest UART.
No init-body marker, guest prompt, guest input/response or `uname -m` response
appears. No new framebuffer capture belongs to this run.

The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-24.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-24-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch24.sh)
preserve one physical attempt. The FIFO remains metadata only. The cumulative
raw transcript extends all 578,667 bytes of S23, including the intervening
helper preparation described below.

#### Acceptance helper prepared, not executed

The reviewed [bounded acceptance helper](evidence/p0-physical-linux-20261217/first-physical/guest-accept-once.sh)
was staged only at `/run/p0/guest-accept-once95a3.sh`, 8,173 bytes, SHA256
`57cd56b39feeeb44c2ace9c0f7fa659a2739f1f68a6b8e7ccb35fe6087119f62`.
Its archive member is byte-identical to the reviewed file. The
[staging receipt](evidence/p0-physical-linux-20261217/first-physical/guest-accept-staging.json),
[BusyBox check](evidence/p0-physical-linux-20261217/first-physical/guest-accept-busybox-check.json)
and [cut check](evidence/p0-physical-linux-20261217/first-physical/guest-accept-cut-check.json)
have exact matching slices in the cumulative S24 raw serial. Actual host
checks confirm shell parsing, required applet presence and the narrow `cut`
behavior. They do not execute the helper's delivery path.

The [helper description](evidence/p0-physical-linux-20261217/first-physical/guest-acceptance-helper.md),
observer, synthetic test source and [local validation](evidence/p0-physical-linux-20261217/first-physical/guest-accept-local-validation.json)
are retained. Local FIFO/process/parser checks use the host shell and GNU
applets; they are not physical BusyBox delivery tests. **No helper execution,
guest commands or acceptance result belongs to this preparation.**

### Sample 25: register/shift continuation passed, then memory PCMPEQB

This run uses combined reviewed source
`80cf9032055c64d01812c80779bdc965bb6eb9c0`, tree
`f4ab0624e280f06ce96175021de6d8821d08f126`. Core `6faefc00` adds the observed
register MOVDQA, immediate PSRLDQ and register POR forms. The combined source
also includes the independently reviewed flags/FX/XMM telemetry originally
authored at `1e250483`. Its `tools/linux/replay.c` is byte-identical to that
reviewed file, SHA256
`c3635fd81b857464fdde7b451766a8ac7969b9dea6ed14c5d258c05445b495c8`.
The [local validation receipt](evidence/p0-physical-linux-20261217/first-physical/simd25-local-validation.json)
retains that original scope. These observations are emitted after stopping
and do not add guest commands or change the guest state.

The [build receipt](evidence/p0-physical-linux-20261217/first-physical/strcmp25-build-receipt.json)
identifies the 926,936-byte static AArch64 ELF, SHA256
`a29b3b55511b78c38062a121c91e36f18bf0321d62a7a0832064c1a333b86d94`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/strcmp25-transfer-manifest.json),
launcher digest and actual driver hash checks bind that executable to S25.
Kernel, initramfs, profile16, FIFO and runtime limits remain unchanged.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/strcmp25-github-publication.json)
retains both ordered source mappings:

| Local source | Published metadata variant | Identical tree |
|---|---|---|
| `6faefc00` core | [`de681213`](https://github.com/Garyu-tt/skrillex/commit/de681213134db32df144c83997cafcd603b62641) | `a411e7f3f22dad140935849f7a2c231e51adf064` |
| `80cf9032` combined runtime | [`d4904512`](https://github.com/Garyu-tt/skrillex/commit/d4904512876e22409da63cbbddfc520ff4e725c4) | `f4ab0624e280f06ce96175021de6d8821d08f126` |

The complete trees and ordered parents were verified. The
[CI receipt](evidence/p0-physical-linux-20261217/first-physical/strcmp25-github-ci.json)
records three successful workflow runs on the combined published head;
the actual runtime source remains local `80cf9032`.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 25, register/shift continuation plus flags/XMM telemetry | 121,404,804 | 29,288 | 13,450,988 | 14436.49 → 14599.06 s (162.57 s) | Raw `3`; unsupported memory PCMPEQB at RIP `0x4ba06c` |

The run advances 453 retired instructions and 153 native syncs beyond S24,
with unchanged calls. Captured bytes `660f740f660ff8c866440fd7c9d3ea` begin
with `PCMPEQB xmm1,XMMWORD PTR [rdi]`. Final RDI is `0x7f2cb8e88360`; the
runner memory field `0x5be970` is retained separately and is not that effective
operand address. Final RCX is `0xa`, RDX is `0xffff`, and RSI is `0x5be970`.
The adjacent bytes identify instruction context without asserting execution.

All 16 GPRs, both 64-byte operand probes and the new flags/FX/XMM observations
are preserved. RFLAGS is `0x246`, the printed defined mask is `0x7f`, FX is
initialized, and MXCSR is `0x1f80`. All 16 XMM byte arrays are retained in
runner.log and the machine-readable observation without lane reinterpretation.
The separate reference run matches every captured line exactly, including
these new fields. This is a comparison of the reported state subset, not
complete guest RAM or machine-state equivalence.

Guest UART remains the same 5,269 bytes through `Run /init as init process`.
There is still no init-body marker, guest prompt, guest input/response or
`uname -m` response. The acceptance helper remains staged only, and no new
framebuffer capture belongs to this run. The
[complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-25.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-25-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch25.sh)
preserve one physical attempt, with FIFO metadata unextracted. The cumulative
raw transcript exactly extends S24. Continue from the memory PCMPEQB boundary
using the captured state and the existing RAM host.

### Sample 26: memory PCMPEQB passed, then register PCMPEQD

This run uses reviewed source
`19f53a8d2926f6ae1d70a9bd503b45d6a2170ce8`, tree
`3503f5a647ef346e73b9ddd15f6d0115e3b50fb0`, adding the observed PCMPEQB
memory operand. Full post-stop telemetry is inherited unchanged. The
[build receipt](evidence/p0-physical-linux-20261217/first-physical/pcmpeqb26-build-receipt.json)
identifies the 926,936-byte static AArch64 ELF, SHA256
`7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d`.
The [transfer manifest](evidence/p0-physical-linux-20261217/first-physical/pcmpeqb26-transfer-manifest.json),
launcher digest and actual driver hash checks bind that executable to S26.
It retains the original pinned BusyBox/initramfs, kernel, profile16, FIFO and
execution limits.

The [publication receipt](evidence/p0-physical-linux-20261217/first-physical/pcmpeqb26-github-publication.json)
maps the local build source to
[`e1bda71c0515d03f6f1f3f421e4a15189058e3b3`](https://github.com/Garyu-tt/skrillex/commit/e1bda71c0515d03f6f1f3f421e4a15189058e3b3),
with identical complete trees and equivalent parent trees. The
[CI receipt](evidence/p0-physical-linux-20261217/first-physical/pcmpeqb26-github-ci.json)
records three successful workflow runs on that published head. Actual build
and execution retain the local source identity.

| Sample | Retired | Calls | Native syncs | Host uptime interval | Actual stop |
|---|---:|---:|---:|---|---|
| 26, PCMPEQB memory continuation | 121,426,998 | 29,291 | 13,458,761 | 15214.59 → 15378.20 s (163.61 s) | Raw `3`; unsupported register PCMPEQD at RIP `0x45b2ba` |

S26 advances 22,194 retirements, three calls and 7,773 native syncs beyond S25.
The captured bytes `660f76c00f29055b111900e8e6faff` begin with
`PCMPEQD xmm0,xmm0`; the adjacent MOVAPS store is context, not a retirement
claim. The runner memory field `0x5ee4d6` is separate from this register
instruction. All 16 GPRs are retained, including RSP `0x7ffe16955ed0`,
RSI `0x1540` and RDI `0x5ee180`. RFLAGS is `0x246`, the printed defined mask
is `0x7b`, FX is initialized and MXCSR is `0x1f80`. All 16 XMM arrays are
preserved; XMM0 is all zero at the stopping instruction.

The RSI probe returns **zero bytes**, while the RDI probe returns 64 bytes.
The empty probe is not a captured zero-filled buffer, and the log does not
establish its failure cause. The matching primary reference run reproduces
every captured stop/guest-state line, including this empty probe, and the
exact 5,269-byte guest UART. Neither execution shows an init-body marker,
guest prompt, guest input/response or `uname -m` response with this initramfs.
There is no new framebuffer capture or acceptance-helper execution in S26.

The [complete archive](evidence/p0-physical-linux-20261217/first-physical/sample-26.tgz),
[member index](evidence/p0-physical-linux-20261217/first-physical/sample-26-index.json)
and [launcher](evidence/p0-physical-linux-20261217/first-physical/launch26.sh)
preserve one physical attempt, with FIFO metadata unextracted. The cumulative
raw transcript exactly extends S25. Any alternative musl initramfs has a
different identity and must have separate execution evidence; its result
cannot be substituted for this primary-input sample.

#### Separate hosted reference comparison

The auxiliary [reference evidence set](evidence/p0-reference-linux-20261218/README.md)
preserves six primary-input x86_64-host runs with the same pinned inputs, diagnostic gates,
profile16, budgets and command line. At source `e4d1e19`, the reference run
reproduces physical S21; at `84663f7`, it reproduces physical S22; and at
`1cebe840`, it reproduces physical S23; at `abc756f2`, physical S24; and at
`80cf9032`, physical S25; and at `19f53a8`, physical S26. Mechanical
comparison confirms identical stop lines, all 16 captured GPRs, instruction
windows and complete UART logs. S24 and S25 also match both 64-byte operand
probes; S25 and S26 additionally match flags, FX status/MXCSR and all 16 XMM
arrays. S26 matches its empty RSI probe and 64-byte RDI probe distinctly.
Other uncaptured machine state is not asserted
to be identical, and native replay sync counts are not reference counters.

The reference elapsed times are 111.719039, 111.423989, 110.903962, 111.868600
112.192817 and 112.721790 seconds. These
come from different host hardware and help schedule diagnostics alongside
the physical cycle; they are not a same-hardware emulator benchmark or
additional Switch samples. Physical acceptance flags remain based on the
Switch records above. The isolated source worktrees, compiler/build receipts,
bounded wrappers and exact logs are retained separately.

### Sample 27: musl image reaches init, interactive uname and the framebuffer

S27 reuses the already built and RAM-transferred static AArch64 `19f53a8`
runner from S26: 926,936 bytes, SHA256
`7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d`.
Published metadata variant `e1bda71c` has identical complete tree `3503f5a6`.
The diagnostic kernel, profile16, 1,536 MiB RAM, no-disk configuration,
3.2-billion-instruction/440,000-call limits and 600-second TERM bound stay fixed.
Only the guest initramfs changes to the 118,215-byte musl image, SHA256
`76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08`.
The [image review](evidence/p0-musl-shell-20261218/musl-image-independent-review.json)
confirms that only the BusyBox cpio payload changed; all 23 other entries,
including `/init`, are unchanged. Standard upstream `uname` still performs the
guest syscall. Compiler vectorization options are not a general no-SIMD claim.

The [exact launcher](evidence/p0-physical-linux-20261217/first-physical/launch27.sh)
and archived driver bind all three verified input hashes to the single physical
run. Start uptime is `16314.12`; runner PID/starttime is `1832` / `1631412` on
the unchanged host boot ID. The guest prints its actual init-script body and a
prompt. The reviewed v2 helper is hash-verified and syntax-checked on the
physical BusyBox host before its sole invocation. Its identity checks and
three-second bounded writer are retained in the final archive.

The 181-byte command uses nonce `9614b411172563a1d28168120ea2464b`; its before
and prewrite snapshots are the same 5,337-byte prompt-ending prefix. Writer
status `0` with stable identity records delivery. Its immediate 5,338-byte after
snapshot is not treated as acknowledgement. The later exact 5,662-byte
[response](evidence/p0-physical-linux-20261217/first-physical/sample-27-response.serial)
contains this contiguous block and a new prompt:

```text
P0-BEGIN:9614b411172563a1d28168120ea2464b
x86_64
6.12.117-skrillex-p0
P0-ARITH:346
P0-END:9614b411172563a1d28168120ea2464b
skrillex-p0#
```

The command computes `17 * 19 + 23`; none of the expected architecture,
kernel-release or arithmetic-result lines is present literally in the input.
The unchanged [observer receipt](evidence/p0-physical-linux-20261217/first-physical/sample27-response-observation.json)
requires complete anchored response lines and a subsequent prompt. Source,
process and physical-host identity are verified separately; the parser's raw
`guest_acceptance_claimed=false` scope is preserved. The
[live](evidence/p0-physical-linux-20261217/first-physical/sample27-independent-live-review.json)
and [cumulative](evidence/p0-physical-linux-20261217/first-physical/sample27-independent-cumulative-live-review.json)
independent reviews confirm the single actual invocation and complete raw chain.

The ARM host relays actual guest UART through bounded `tail -f` to tty0. At
uptime `16503.353030995`–`16503.367342349`, the reviewed read-only mmap helper
captures actual `tegra_fb` rows. The [archive](evidence/p0-physical-linux-20261217/first-physical/fb27-shell.tgz)
contains the raw 3,686,400 pixel bytes, unchanged before/after layout and
state records. All six bounded exports reconstruct that archive exactly.
The [derived image](evidence/p0-physical-linux-20261217/first-physical/fb27-shell-landscape.png)
shows the init banner, command and complete response, including `x86_64` and
new prompt. The source framebuffer is 720×1280, 32 bpp, stride 2,880; the PNG
is a byte-verified BGRA-to-RGB decode and 270-degree rotation only. Active VT1,
fb0 running state and backlight readbacks accompany the capture. The two bottom
fbmem diagnostics are host ioctl messages. This is physical framebuffer
rendering evidence with active display state, without an optical photograph.
The later live-export snapshot at `16624.01` is not a first-response timestamp.

The [final archive](evidence/p0-physical-linux-20261217/first-physical/sample-27.tgz)
and [verification](evidence/p0-physical-linux-20261217/first-physical/sample27-final-verification.json)
record raw `143`, `Terminated` and `SAMPLE27_COMPLETE status=143` at the
preconfigured 600-second deadline. Host uptime is `16314.12` → `16914.16`,
600.04 s. Every earlier live regular member except the growing driver remains
identical. Final UART is 5,686 bytes, SHA256
`d3bf58927f45110dbd9eb9b8a30588b3da2a9575cf1dec0d11b0d74b45321fd7`:
the saved successful response plus exactly the 24-byte kernel RNG message.
The response parser remains tied to the earlier accepted snapshot; the final
log is not required to end in a prompt after asynchronous kernel text.
No additional input or unsupported/page-fault stop occurred. Last printed
progress is 264,112,079 retirements / 158,245 calls / RIP `ffffffff8113d0f3`,
and last printed native syncs are 97,520,000; these are not exact final totals.
The same host boot and active display/backlight state are read back after
termination at uptime `16959.21`. The guest and bounded display relay have ended.

The [boot bundle](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle.tar.gz),
3,196,330 bytes, SHA256
`5a2b8d07659cde1343fe5a417397d5fd90c48b3c8db702dcbf18337748568eb1`,
is retained in Git with the exact three working payloads, complete runtime
source snapshot, original launcher, build recipes/configurations and receipts.
Its [manifest](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle-manifest.json)
and [final independent review](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle-independent-review.json)
verify all 39 files and exact original source tar. Packaging records' pending
review fields remain historical; the separate final review approves the
unchanged archive. Clean musl reproduction matches seven outputs, while the
prior independent kernel reproduction is retained. The runtime has its exact
original output/source/toolchain receipts; no new second AArch64 build or
cross-toolchain byte identity is claimed. Pinned external source archives and
toolchain binaries are recorded dependencies, not embedded copies.

The [current handoff](P0-PHYSICAL-SHELL-20261218-HANDOFF.md) records the working
combination, reproduction path, accepted evidence and preserved rollback scope.
Original Ubuntu/glibc compatibility work and candidate `796464f`'s hosted page
fault remain separate from this successful minimal-shell result.

## Evidence and retained boundaries

| Raw record | Bytes | SHA256 |
|---|---:|---|
| [first-physical-sample-01.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-01.serial) | 1,976 | `81b3694291d6a85f0d39d1404d531373ddaac6fb26bb3106b9236411b29cf7cc` |
| [first-physical-sample-02.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-02.serial) | 4,672 | `c6a3bf7b6c870fef0c97ee6ea14502784e11c91bc1f3e7a1a93cd28a91486576` |
| [first-physical-sample-03.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-03.serial) | 61,058 | `bac736e48e2451e589eaf25b70d8d3ce93c75f50548d20cc84fd668af19b456a` |
| [samples-01-03.tgz](evidence/p0-physical-linux-20261217/first-physical/samples-01-03.tgz) | 37,648 | `c771c413677cfce97d66146b4806610370ed90420880d3f505b22ee246ee0c14` |
| [first-physical-sample-06.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-06.serial) | 76,761 | `ee9abe59414993175c163dd3005bdaed0a8ac8f2fb89f204b8eeca70a7ca6274` |
| [samples-04-06.tgz](evidence/p0-physical-linux-20261217/first-physical/samples-04-06.tgz) | 2,374 | `5a4bf1bce4f6d47d07044cc466af89ca24af9db55ec4cfcf40109bbbbf546cd1` |
| [first-physical-sample-07.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-07.serial) | 86,610 | `ab922719c02fcf3e00c5ca5ca2ec544bd41895aae46dc3457e406535fb453a6b` |
| [sample-07.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-07.tgz) | 1,151 | `d427974409ba7e2b69e9ead51b2ec89a2b7f1483662a5a7b71da611ce2a6332d` |
| [first-physical-sample-08.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-08.serial) | 95,329 | `54400f94f3680097cf443537a30da26183430c55220dd96fa602341a9c30797c` |
| [sample-08.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-08.tgz) | 1,361 | `896a7a419cdc3ae37afd3395b93569828e45676ea60a9aefb2f77809474d51a4` |
| [first-physical-sample-09.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-09.serial) | 107,197 | `7f8f13603ab8643cf0ab9d9fd3a372b4101b99fb828c249cc0dce9806412b55c` |
| [sample-09.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-09.tgz) | 1,681 | `05a59bce842ee9d6b45f4f8e299f5c1451eb44b9f06491ea996d6b6fcf6be28c` |
| [first-physical-sample-10.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-10.serial) | 119,837 | `7859f2c1bc987cbadb7a9d40ef7176302c045dc40491eeea72a9baad7cf122a2` |
| [sample-10.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-10.tgz) | 2,600 | `2e1bc82ed99c5ddec1466e51e57648afa62b3bbb344dd67cd663326a236f29ef` |
| [first-physical-sample-11.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-11.serial) | 138,889 | `05decf726d4d0cc477d8c27361e04e1b5b34ab9198f13dfd584230f6d60288bf` |
| [sample-11.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-11.tgz) | 6,545 | `f29a1aa37678df6163e4eca7f966edf44a4f670ac0f174811031e51f57fa42a4` |
| [first-physical-sample-12.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-12.serial) | 160,903 | `8af523f28d3ecba9c6b5a3bcc27db3f19554cf1e952620c300d17f602e6a1482` |
| [sample-12.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-12.tgz) | 9,842 | `0def15f6b19605b2e517ea27a49445d7bb85aa1fc717ca0987a28a296eae6f68` |
| [first-physical-sample-13.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-13.serial) | 184,683 | `0a115f720d8954af7a10c6738c5dfb2bce1881ab1f57b046b26ac09f9befa4a0` |
| [sample-13.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-13.tgz) | 9,869 | `cb460917b39cff406c7409b23b724929058c7776e017f64d59f3c97fc13ad36d` |
| [first-physical-sample-14.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-14.serial) | 209,186 | `e28383fdf63e402792261e9d170762bfde454eca04deb3639a43cf212e4f72a1` |
| [sample-14.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-14.tgz) | 10,223 | `3a16aafd462991be7100e1f9bc96cf4c3c2248b81091d27cbed59f74dc141753` |
| [first-physical-sample-15.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-15.serial) | 233,094 | `c8876dd888a1894ddf397c0a64ff456e64d1d90b19084a4b7976f1143dc150c2` |
| [sample-15.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-15.tgz) | 9,906 | `c2a93e4ad035bf352057922e417df951082fc1d6c45e81567ed4f5dbbcb27ec9` |
| [first-physical-sample-16.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-16.serial) | 266,288 | `78ac1c49f63bbb2c3adb2ff6244afe6844d61865c84b6f1d552cab30864e5604` |
| [sample-16.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-16.tgz) | 9,922 | `e1062d6104baa9d31b8101de1c94b29bbfce9a00f1da3f1e6eafa2cdf2591fd4` |
| [first-physical-sample-17.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-17.serial) | 305,188 | `84a556871dbb1cc6a7affadd67adc84ea27ff6fcb7bac98abf2ce9231b9a7c11` |
| [sample-17.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-17.tgz) | 9,873 | `5d31b0e98cd9c346a334d907262990c38a09af3c0091d1b3f50b36de89fa10da` |
| [fb17-progress.tgz](evidence/p0-physical-linux-20261217/first-physical/fb17-progress.tgz) | 4,410 | `b8aeaff270b35633383c172749080b62ae3533019d674ba27dc5c750061d7cc6` |
| [fb18-resume-exact.tgz](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-exact.tgz) | 45,952 | `7b666618948b7bdd32745e1e1b0ef8a1921fdb0398f6117311d3b8fab9740e3a` |
| [fb18-resume-landscape.png](evidence/p0-physical-linux-20261217/first-physical/fb18-resume-landscape.png) | 33,943 | `e56ef27b9476a8ecddc28de4c047071ab83df7918a8d43ec3adfdb6fe4ab5660` |
| [first-physical-sample-18.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-18.serial) | 459,096 | `e5a08ff4a37eadee14f1ca9511b733cb4a56fa90ee855c037609986a03eabfad` |
| [sample-18.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-18.tgz) | 9,835 | `4e4db5375c8861400293430d4a0aadd1ef51e6510c2202b78b5d1bdb24860c36` |
| [first-physical-sample-19.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-19.serial) | 481,328 | `c681139074d9f485d5ff243c9be34697c68ba29a99b89c054bc500bb1dffc6ca` |
| [sample-19.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-19.tgz) | 9,846 | `480dc987a77d5f41e1b302a9914304c66ad755b626e4db0524f83d5de91475c4` |
| [first-physical-sample-20.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-20.serial) | 506,007 | `3311b48659ca0465bb6970dd7ed5c07cb920f34cb0d1ecbc593327652444f1e4` |
| [sample-20.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-20.tgz) | 9,937 | `f1567006fac20ef0bd4cc9ce35bf5f918e9b1f73fc4727b6b417438b6b92844b` |
| [first-physical-sample-21.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-21.serial) | 529,846 | `8b495ff19cf65c1a00271c955c95ff5b5803827001da4ec6cdc42055acaa6dc2` |
| [sample-21.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-21.tgz) | 9,954 | `b7f9ec67a8e50ecf7b6cb4f3dbf06ea2e65a3c956c86d363707044ce70684847` |
| [first-physical-sample-22.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-22.serial) | 553,658 | `fc55ee7daaa9764f3056bfffba2edf4dacd9c6b21818775f477c1d47ce0f46e5` |
| [sample-22.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-22.tgz) | 9,927 | `2f2fbf03c35083d3e660c083bd7c76126e03431fb30cbab35a53df59cbbfb953` |
| [first-physical-sample-23.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-23.serial) | 578,667 | `ae16dd368d123b998da7fc379c6f97bd30337ae02d305910c36e0ba27ac2dd54` |
| [sample-23.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-23.tgz) | 9,950 | `2a53b62b0bc5734f6144dd5b0c9baa231ff27f68366a59b25aba730089bf07f1` |
| [first-physical-sample-24.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-24.serial) | 611,030 | `42f2a7f06b7ec014e4ecc19a9f750d4695bba63bf5a2bec85e6c92003dac89b4` |
| [sample-24.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-24.tgz) | 12,487 | `5c479f35c0737ab9dbe3033024e6ce395faded1ec7ae66b64f6769d56fb8b747` |
| [first-physical-sample-25.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-25.serial) | 636,659 | `cc10d7abb9605374c1c4f424b327939547a8e55c097c0eaa94c5e08a25c04849` |
| [sample-25.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-25.tgz) | 10,206 | `44e68c5b63b505b8e1630d888f296f98839c30582274d50ec8f3ead66393c35a` |
| [first-physical-sample-26.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-26.serial) | 661,971 | `5c805ce89570f89182c1cb726989cf0fc82201a91b99850db7d92d57428352c4` |
| [sample-26.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-26.tgz) | 10,110 | `293dee4a37047d5151d039071fe983e97d22cd7ed577f0e00bf5344ba546a367` |
| [first-physical-sample-27-live.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-27-live.serial) | 795,841 | `53751055e0f9b5299de38ece1a1f6ad5072539b17426859c7b93ffadc485887f` |
| [sample-27-live.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-27-live.tgz) | 24,272 | `2d79737d4af5957dd2598d385a1a6b9c1d7614858a9acfb483b069e914e636cb` |
| [first-physical-sample-27.serial](evidence/p0-physical-linux-20261217/first-physical/first-physical-sample-27.serial) | 899,595 | `f1c7c2778bdf5e6f5801dedc1625681661475ce03a8f3ffa298cda67706d9be1` |
| [sample-27.tgz](evidence/p0-physical-linux-20261217/first-physical/sample-27.tgz) | 71,550 | `461308e674527e4045c2140e26a28a76d2e0e8e0bff156072bde88535aee1bbc` |
| [sample-27-response.serial](evidence/p0-physical-linux-20261217/first-physical/sample-27-response.serial) | 5,662 | `cc22e940e450bf28ae9cb718fec291181a6110d392b3cd065c7bb27732a7cad6` |
| [sample-27-final-guest.serial](evidence/p0-physical-linux-20261217/first-physical/sample-27-final-guest.serial) | 5,686 | `d3bf58927f45110dbd9eb9b8a30588b3da2a9575cf1dec0d11b0d74b45321fd7` |
| [fb27-shell.tgz](evidence/p0-physical-linux-20261217/first-physical/fb27-shell.tgz) | 46,141 | `162c8b499677aab66af4fd65d9afec36cd9f5f0dc33dbf91203d95ba304cb25f` |
| [fb27-shell-landscape.png](evidence/p0-physical-linux-20261217/first-physical/fb27-shell-landscape.png) | 32,871 | `0a590887e3825106a8eab57442bfb9a60a7a5282e972b68f4e64c6a107306677` |
| [physical27-boot-bundle.tar.gz](evidence/p0-physical-linux-20261217/first-physical/physical27-boot-bundle.tar.gz) | 3,196,330 | `5a2b8d07659cde1343fe5a417397d5fd90c48b3c8db702dcbf18337748568eb1` |

Captures are cumulative: 02 starts with the exact bytes of 01, and 06 starts
with the exact bytes of 03; 07 starts with 06, 08 with 07, 09 with 08, 10
with 09, 11 with 10, 12 with 11, 13 with 12, 14 with 13, 15 with 14, 16 with 15,
17 with 16, 18 with 17, 19 with 18, 20 with 19, 21 with 20, 22 with 21,
23 with 22, 24 with 23, 25 with 24, and 26 with 25. S27 live extends the exact
661,971-byte S26 capture; S27 final extends the exact 795,841-byte live capture.
The two S27 archives are snapshots of one run, not separate boots. The archives
preserve individual sample files.
Do not count earlier samples twice. Original CRLF and terminal control bytes
are preserved; scoped Git attributes prevent newline conversion. The
machine-readable summary is
[physical-observation.json](evidence/p0-physical-linux-20261217/first-physical/physical-observation.json).

The [staging plan](evidence/p0-physical-linux-20261217/first-physical/stage-v1-plan.json),
[staging result](evidence/p0-physical-linux-20261217/first-physical/stage-v1-result.json),
and raw UTF-16 [protected baseline](evidence/p0-physical-linux-20261217/first-physical/protected-before-manifest.json)
are preserved. Staging completed at 22:36:40.471352 UTC after payload and INI
read-back and successful before/after checks for all 15 protected files.
Those include working A, shared IPL, common firmware, and both A/B journal
records. The write list contains only eight files in the new private prefix
and its one additional INI.

The [post-stage A/B observation](evidence/p0-physical-linux-20261217/first-physical/33-after-stage-ab.json)
at 22:37:23.667648 UTC records running and confirmed A, sequence 132, no trial,
and zero attempts remaining. A matches its journal. The retained B payload does
not match its journal and is not qualified for activation by this result.
No post-launch protected-file comparison is inferred from the serial logs.

The reviewed [driver source](evidence/p0-physical-linux-20261217/first-physical/stage-driver-source.txt)
is retained as LF text. The actual Windows plan records its CRLF hash;
[stage-driver-line-endings.json](evidence/p0-physical-linux-20261217/first-physical/stage-driver-line-endings.json)
shows that LF-to-CRLF conversion alone exactly reproduces that hash. The
current SC7 B01 file, with fuse-version header 25, is retained. The
[recovery qualification](evidence/p0-physical-linux-20261217/l4t49-recovery/README.md)
records the archive differences and live launch guard. No suspend was requested.

The reference and fixed-two-way binaries were transferred only into `/run/p0`.
Their [reference](evidence/p0-physical-linux-20261217/first-physical/reference-transfer-manifest.json)
and [fixed-two-way](evidence/p0-physical-linux-20261217/first-physical/fixed2way-transfer-manifest.json)
manifests match the wire and decoded ELF hashes printed by the physical host
in capture 06. Normalized LF driver sources are retained for context;
[their line-ending receipt](evidence/p0-physical-linux-20261217/first-physical/transfer-driver-line-endings.json)
records derived CRLF variants without claiming that local LF and executed
Windows script hashes are identical. Historical transfer/build
`physical_execution=false` fields are preserved at their original scope.

S27 verifies the guest init body, bidirectional command/response, `uname` and
active physical framebuffer rendering. Persistent installation, the original
Ubuntu compatibility target, independent optical observation and the separate
direct bare-metal path remain outside this result. Preserve
`memory_ownership_verified=false`, `all_dma_verified=false`,
`cpu_stop_verified=false`, and `launch_authorized=false` for that direct path.
Native Linux managing this hosted process does not satisfy those independent
receiver admission conditions.

## Review branches

The Primary GitHub connector confirms that both continuations are open Draft
PRs, unmerged at this observation:

- [Exoboot #284](https://github.com/Garyu-tt/exoboot/pull/284),
  `p0/physical-linux-20261217` → `integration/b130-shared-ui-20261217`,
  stacked on [#283](https://github.com/Garyu-tt/exoboot/pull/283).
- [Skrillex #1668](https://github.com/Garyu-tt/skrillex/pull/1668),
  `p0/physical-linux-shell-20261217` → `integration/b130-ubuntu-20261217`,
  stacked on [#1656](https://github.com/Garyu-tt/skrillex/pull/1656).

The [S16–S18 Exoboot publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s18-github-publication.json)
preserves three separately reviewed checkpoint trees:

| Local checkpoint | Published metadata variant | Identical tree |
|---|---|---|
| `68eee8b0` | [`c9704b89`](https://github.com/Garyu-tt/exoboot/commit/c9704b89300e34e5ec903ff923c7059f9b52890c) | `dcc85712905baa476cdcb7bcdca493ba5d1bac24` |
| `ca87d505` | [`6b74f674`](https://github.com/Garyu-tt/exoboot/commit/6b74f67499921759861997421e0be193f1a24e9c) | `17b60ffb4ad57369706083d7c63b1ae247a5b1cd` |
| `c13943ab` | [`644cce27`](https://github.com/Garyu-tt/exoboot/commit/644cce2717775009ae2af18a1a2127e6ea24cf32) | `d465a6fcb778c607fdd6686bf3935e4c08ce24d5` |

Publication uses one no-force update with expected head `7aac17f`; Git-ref and
PR readback agree on the new tip. Metadata and mapped parent commit IDs differ,
while each complete tree and blob identity is preserved. The local checkpoint
commits are unchanged. The retained [Exoboot CI snapshot](evidence/p0-physical-linux-20261217/first-physical/exoboot-s18-github-ci.json)
contains all 140 observed workflow runs: 92 successful, 15 in progress and 33
queued. `complete_collection` describes the inventory coverage, not completion
of all workflows; `all_success` is false. This is a fixed observation of that
published head and does not qualify a new firmware deployment or guest boot.

The later [S19 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s19-github-publication.json)
maps local Exoboot `d84523df915d174f24bd1ce4aab9633929f5dc65` to published
[`0169a68f3649881db77208a4a2fa7387caffb499`](https://github.com/Garyu-tt/exoboot/commit/0169a68f3649881db77208a4a2fa7387caffb499),
with identical tree `73ebbf96aa9aff2472b843323bb2451051ec63f0` and equivalent
parent trees. It records a fresh expected-`644cce27` no-force update and
direct-ref/PR readbacks. No new CI completion snapshot is asserted for that
head; the 140-run observation above stays attached to `644cce27`.
The subsequent [S20 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s20-github-publication.json)
maps local `d75638c81cd3084c2b19412af96db196f6731b24` to published
[`e466f07fcd8c4adfd0136bdd91c85da9fd2239b9`](https://github.com/Garyu-tt/exoboot/commit/e466f07fcd8c4adfd0136bdd91c85da9fd2239b9),
with identical tree `d1185ff89be04796fe74e5c0b305c7e7de980a90`, equivalent
parent trees and an expected-`0169a68f` no-force update. Direct-ref and PR
readbacks agree. It adds no new CI completion claim.
The [S21 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s21-github-publication.json)
maps local `3edf88b02aff0b5d5252e61dee97c20a61585ae1` to published
[`2a24dd2ddc69daee2cf7d1d6deb2412ff0ddbe6d`](https://github.com/Garyu-tt/exoboot/commit/2a24dd2ddc69daee2cf7d1d6deb2412ff0ddbe6d),
with identical tree `eb00c260cadefa2f430c2493ff9401e790e85fc9`, equivalent
parent trees and an expected-`e466f07f` no-force update. Direct-ref and PR
readbacks agree; no CI completion is inferred from that publication.
The [S22 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s22-github-publication.json)
maps local `602307be68052c8cf399fdb48919276e709cb44c` to published
[`ba8abfcba80af209a8ec44742b49eb559d7a7fe3`](https://github.com/Garyu-tt/exoboot/commit/ba8abfcba80af209a8ec44742b49eb559d7a7fe3),
with identical tree `2163f3bb5fe15c7e0a2f79baeba2160eecbc7e6f`, equivalent
parent trees and an expected-`2a24dd2d` no-force update. Direct-ref and PR
readbacks agree. Its physical and separate reference observations retain
their original scopes; publication adds no CI completion claim.

The [S23 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s23-github-publication.json)
maps local `cf9f6eb6e339a459ef2bc1d317cbcf9c8c13adc0` to published
[`90cb83ed76d85842042cebe6f5776eb5c4de2e9d`](https://github.com/Garyu-tt/exoboot/commit/90cb83ed76d85842042cebe6f5776eb5c4de2e9d),
with identical tree `43ae47f98510fa3ae308e83ccffe3dee3c6064fd`, equivalent
parent trees and an expected-`ba8abfcb` no-force update. Direct-ref and PR
readbacks agree. No CI completion is inferred from this publication.

The [S24 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s24-github-publication.json)
maps local `3f2904ff686b56a408fad91ee26a33ee91e96a9d` to published
[`f21e45a54e30390a072841bec655b9a17753321c`](https://github.com/Garyu-tt/exoboot/commit/f21e45a54e30390a072841bec655b9a17753321c),
with identical tree `8b34ec95a223ecf254109c2ba440279967b1270a`, equivalent
parent trees and an expected-`90cb83ed` no-force update. Direct-ref and PR
readbacks agree. It adds no new CI completion or helper-execution claim.

The [S25 publication receipt](evidence/p0-physical-linux-20261217/first-physical/exoboot-s25-github-publication.json)
maps local `ea39ccd4a0f57e323ba4289b83ddabe59962604e` to published
[`7e7a67bd9961ccbd0487dff6f23f976ccdeac1d0`](https://github.com/Garyu-tt/exoboot/commit/7e7a67bd9961ccbd0487dff6f23f976ccdeac1d0),
with identical tree `91f748e7b6513eeed090a97ff34fd7fd4e451533`, equivalent
parent trees and an expected-`f21e45a5` no-force update. Direct-ref and PR
readbacks agree. It adds no new CI completion claim.

This report includes evidence through sample 26. Subsequent fixes or physical
results extend it in a separate commit; they must
not replace these Ubuntu-input observations or promote pending guest-boot
criteria to success.

Root's latest read-only default-ref comparison at 23:05 UTC still reports
Exoboot `master` at `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781` and
Skrillex `main` at `eb5cd79e192554eef3b8a71f49257730c673d2d2`, both
`identical`, zero ahead/behind commits and zero changed files. No new default
branch source delta was present at that check.
