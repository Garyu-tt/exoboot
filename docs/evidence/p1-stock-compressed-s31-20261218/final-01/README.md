# Physical S31: original init ISA rejection and preserved host termination

The original Ubuntu kernel reached `/init`, the original libc rejected the
virtual CPU ISA level, PID 1 exited with status 127, and the guest kernel
panicked. The coordinator subsequently sent one identity-checked SIGTERM to
the owned native runner. Its supervisor recorded raw status **143**. These are
separate guest and host outcomes. S31 did not establish KDE, a guest GPU frame,
guest acceleration, or a complete x86 CPU baseline.

This packet closes the physical run launched in [start-01](../start-01/).
It preserves the original device archive, a materialized copy of its regular
files, export receipts, and a continuous serial prefix. It does not replace
or rewrite the earlier start/progress packets. The saved commands are evidence;
the verifier never executes them or contacts a device.

## Verify the preserved result

From the Exoboot repository root:

```sh
python3 -B docs/evidence/p1-stock-compressed-s31-20261218/final-01/verify.py
```

`manifest.json` seals every file in this directory except itself. The verifier
then checks the underlying archive bytes against the device and exporter
seals, the actual command receipts and serial markers, run identity, frozen
start records, log prefixes, and the summary reconstructed from raw records.
It needs the adjacent immutable `start-01` packet for continuity checks.
`validation.json` records its positive and corruption controls. A PASS means
that this saved evidence is internally consistent with its pinned inputs and
reported boundaries; it is not a new physical run.

The six corruption controls alter a snapshot file, the stop command, a
summary claim, FIFO materialization, the earlier serial prefix and the
compressed COW in disposable copies. Each refreshes the outer manifest before
expecting rejection, so the checks exercise the underlying evidence relations.
Run `python3 -B` on `validate_verifier.py` to repeat them locally. It uses no
device, leaves the original packet unchanged and removes its temporary copies.

## Run and input identity

| Record | Preserved identity |
| --- | --- |
| Host boot | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Supervisor / native runner / memory observer | `14097` / `14550` / `14557` |
| Native runner start time | `6181371` in `/proc` ticks |
| Skrillex source | commit `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree `a3a37993b2203f63f440b75341591e6fed73adf5` |
| Native v3 executable | 523,488 bytes, SHA256 `1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9` |
| Original kernel | SHA256 `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Original initrd | SHA256 `6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863` |
| Compressed immutable block base | 682,305,938 bytes, SHA256 `91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f` |
| Original logical rootfs | 3,221,225,472 bytes, SHA256 `32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202` |
| Reviewed launcher | SHA256 `a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420` |

The 27 actual arguments remain equal to the start packet and runner cmdline.
They select 1536 MiB guest RAM, an 8-billion instruction / 1.1-million call
budget, the original inputs, compressed block base and bounded COW, native
execution, `--gpu-virgl=gl`, `maxcpus=1`, and `graphical.target`. The larger
losslessly expanded initrd, newer CPU work and presenter v4 were not part of
this frozen physical run.

The saved runtime manifest is build provenance. Its original
`physical_execution=false` and build-only scope fields describe the build
qualification at the time that manifest was produced. Actual physical
execution is established separately by this run's launch, process, serial and
device records; those original manifest fields have not been rewritten.

## Guest result and host stop

The final UART is 28,108 bytes, SHA256
`ae4dae743e3eb4931537b40850532d5158edf2e5b24a87f4f5ef44a882b8bc20`.
It is byte-for-byte identical to the UART captured before the host stop:

```text
[  298.837773] Run /init as init process
/lib/x86_64-linux-gnu/libc.so.6: CPU ISA level is lower than required
[  298.982005] Kernel panic - not syncing: Attempted to kill init! exitcode=0x00007f00
```

Both W+X walks completed successfully before this sequence. The earlier
watchdog warnings therefore did not represent an infinite checkwx loop in
this run. The ordinary virtio-block driver had registered the original
3-GiB disk. Neither that registration nor reaching `/init` establishes a
completed root switch or a desktop session.

Command `0038-s31-owned-panic-stop.txt` failed before sending a signal because
`/proc/14550/task/14550/children` was absent on this host. The error is preserved
in the raw serial prefix. The empty `runner.children` file is the artifact of
that failed read; it is not proof of an empty child list.

Command `0039-s31-owned-panic-stop02.txt` checked the unchanged boot,
PID/start time, exact cmdline, preserved init-panic marker and absence of an
earlier stop request before recording the request and sending SIGTERM. The
actual device output contains exactly one standalone
`OWNED_S31_SIGTERM_SENT pid=14550 starttime=6181371` marker. The later status
checks record the runner and supervisor absent, and the final process snapshot
contains none of the three owned run processes. The launcher completed and
preserved `raw-status=143` plus `completion.json`; no natural unsupported-opcode
termination is inferred from that host status.

### Clock domains

| Observation | Clock and recorded time |
| --- | --- |
| Actual run start | Device UTC `2026-12-18T15:49:57Z` (17:49:57 Kyiv) |
| Preserved panic observation | Device UTC `2026-12-18T17:25:04Z` |
| Stop request and supervisor end | Device UTC `2026-12-18T17:27:07Z` (19:27:07 Kyiv) |
| Command 0039 send receipt | Windows UTC `2026-12-18T17:27:12.224282+00:00` |
| Final device seal observation | Device UTC `2026-12-18T17:35:06Z` |

The device and Windows clock observations are retained independently. The
five-second apparent ordering difference does not define a cross-clock
duration or change the event order established by the guarded command and
captured device output. Guest serial timestamps are a third clock domain.

## Progress, presentation and sampled memory

The last periodic progress record is **3,228,682,856 instructions / 396,954
calls**, RIP `ffffffff821efcc3`. It is not an exact retirement count at the
panic or at process termination. The file has no `runtime-stats final=1`
record. All saved accounting-fault and counter-overflow flags are zero.
The pre-stop runner log is a byte prefix of the final 3,258,594-byte log.

There is exactly one presenter record:

```text
native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=0
```

This is the resource-zero clear/cleanup path. It does not prove a guest frame
or guest acceleration. The native backend's successful initialization and
host context operations also do not establish guest rendering. The more
specific v4 presenter counters were not present in the frozen v3 runtime.

All 195 memory samples belong to the same runner PID/start time. Their maximum
VmHWM is **221,536 KiB**, maximum VmRSS **220,756 KiB**, minimum MemFree
**2,563,748 KiB**, and CmaFree stays **515,072 KiB** in every sample. These are
sampled host-process/system observations, not a complete allocation bound for
the guest, GPU or future configuration. The original poststage admission
margin was only 8,552,448 bytes beyond its explicit reserves. A larger initrd,
new runtime or new guest trial requires a fresh admission decision.

## Archive and transport integrity

| Layer | Preserved and checked |
| --- | --- |
| Device snapshot archive | 866,786 bytes, SHA256 `7ca30673f3d60e1773d30c61cc84b40814c7fd41c238520ab25f54e083e047c7` |
| Archive inventory | 71 total tar entries: 65 regular files, one FIFO, five directories |
| `archive-members.json` | 66 nondirectory payload records: 65 regular files and the FIFO |
| Device checksums | All 57 entries in `final-observation-01/files.sha256` match the exported snapshot |
| Transport archive | 40 regular files, matching the corresponding exported bytes |
| Exporter checksums | All 39 artifact records match |
| New serial commands | 18 commands, numbered 27 through 44, each with a matching `sent-once` receipt |
| Serial capture | 93,304-byte prefix; its first 38,172 bytes exactly preserve the original start prefix |

The archived FIFO `sample-31/input` is intentionally **not materialized**.
There are no extracted device nodes or links. The original empty
`sample-31/supervisor-once` lock directory remains represented in the tar
inventory; Git does not preserve empty directories. The verifier checks the
archive directory inventory without inventing a placeholder in the snapshot.
Raw terminal bytes, CR/LF and whitespace are preserved by the nested
`.gitattributes` rules.

## Preserved COW and next boundary

The final device snapshot records COW logical size **268,382,208 bytes**,
400 allocated 512-byte blocks, and SHA256
`e0ff972dfd638fd0085bfb92a4f8dc8230a3a8a3643cab2f3aa49e5206361a71`.
The snapshot tar itself contains COW metadata and its checksum, not the COW
contents. The separately sealed `overlay-01` export preserves those exact
contents without changing the original snapshot archive:

| COW export layer | Preserved identity |
| --- | --- |
| `receiver/root.cow.gz` | 260,729 bytes, SHA256 `904156cf7481ec5cb3fab0413ba732468a3228305459355c9c33c846bbb5fe9d` |
| Decoded COW | 268,382,208 bytes, SHA256 `e0ff972dfd638fd0085bfb92a4f8dc8230a3a8a3643cab2f3aa49e5206361a71` |
| `overlay-evidence.tgz` | 26,809 bytes, SHA256 `ad0d698b439dff01bd872d68d955d74490c38116d63332f62dcfd937b43255c5` |
| Overlay transport | Eight archive members, seven exporter seals, two additional sent-once receipts (45 and 46) |
| Appended serial capture | 94,715 bytes; its first 93,304 bytes exactly preserve the preceding final prefix |

The saved device command first verified the unchanged boot, runner absence
and original COW checksum, then compressed with `gzip -c`, preserving the
device file. The actual success marker and compressed digest are captured.
The local verifier streams the decoded bytes through SHA256 and checks their
exact length without extracting a new mutable overlay. The Windows receiver
also records successful decoded readback. The original COW remains on the
device, and no new guest trial was launched during this export.

Preserve the device COW, original input seals, ramfs evidence, accepted S27
rollback bundle, A-slot, common IPL and SD. The next CPU decision must compare
the original loader/libc requirements with implemented instruction, state,
exception and CPUID semantics. Passing a small instruction subset does not
qualify a complete CPU level, and the guest's ISA check must remain intact.
