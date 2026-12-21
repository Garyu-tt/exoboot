# Native09 physical CPU qualification and S35 launch

Checkpoint: **2026-12-19 13:44:24 UTC / 15:44:24 Europe/Kyiv**.
S35 was running with the pinned native09 runtime at this observation. This
packet retains the completed build qualification, eight actual AArch64 CPU
controls, RAM offload receipts, one S35 launch and its first verified observer.
Read live state before any next operation; this packet does not predict later
guest progress or process lifetime.

## Completed native09 build

The original build finished at **13:11:58 UTC**, raw status zero. It was not
restarted after recovery. The retained qualification archive contains 312
regular files, including the exact 136 command records and 272 raw output
streams. All results match the expected outcomes, including 31 intentionally
nonzero negative controls. The four additional LEA commands extend the 132
native08 commands in the same order.

| Input | Exact identity |
| --- | --- |
| Skrillex source | `df4adc4b074d9fbe96ec29cff298e11bec175c58` |
| Source tree | `c96942e46fef49eeeed87a64275fe843457df393` |
| Exoboot builder | `e9e456beee1d167c19909f8da9726dae9f64bbc1` |
| Builder tree | `a9949e03b333b7437e86527e5e508ffd2e97d098` |
| Builder script SHA256 | `a60fc1559eab7ac4c9f4c74074bb2ba12a14a38bdb6f03400dbd4ff96cc37630` |

`build/independent-review.json` records the independent source, compilation,
library, output and artifact checks. Its original boundary remains explicit:
that local build record export contained no runtime or control ELF payloads.
The physical transfer and launch receipts below subsequently checked the
actual target payloads against those audited seals. The exact artifact audit
and pin mappings were already published in
[`../p1-native09-pins-20261219`](../p1-native09-pins-20261219/HANDOFF.md).

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| Runtime `linux_direct16` | 602,544 | `fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b` |
| Runtime package | 7,488,079 | `278c65edcb655ac17908334469bb48de0625dbfa62116edc37cc10dce8516093` |
| Manifest | 318,711 | `a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900` |
| Artifact audit | 151,186 | `fcaa70312e55b69e3c57b71c7fea55cc59b32193f5908fcb48a59d8d59b3810c` |
| Complete build records archive | 158,929 | `cc827f7e05ce1ec9f64b6d899f27822be3f0700fc910306eaf9d8b22ad2a65e5` |
| Complete physical CPU records archive | 12,663 | `691698ec49707f14b34eae2a80cdedf283b27d0b4cc61fb8313132dc98ee3eb6` |

The transfer allocation is 21,536,768 bytes within the unchanged 32 MiB
allowance. Build output includes a real AMD64 LEA hardware oracle and
AArch64 reference/native execution. This remains the experimental diagnostic
CPU profile; it does not establish complete AMD64-v1 release qualification.

## Eight controls executed on the physical Switch

The sealed dispatcher ran once from **13:32:45 to 13:32:51 UTC** in
`/run/p0/p1-native09-cpu-control-01/run-attempt-5312`. All eight raw statuses
are zero, all stderr files are empty, and each stdout is byte-for-byte equal
to its audited standalone output. Both the complete 138-file export and the
small per-control stdout/stderr/status/seal files are retained here.

| Directory | Control | Raw status | stderr |
| --- | --- | ---: | ---: |
| `cpu/pf` | Page-fault continuation | 0 | 0 bytes |
| `cpu/gp` | CPL3 CLI/STI/HLT #GP recovery | 0 | 0 bytes |
| `cpu/movs` | REP MOVS checked page windows | 0 | 0 bytes |
| `cpu/dense` | Dense two-way native cache | 0 | 0 bytes |
| `cpu/privileged_gp` | MOV CR / INVLPG #GP and MSR controls | 0 | 0 bytes |
| `cpu/divide_fault` | Divide-fault recovery | 0 | 0 bytes |
| `cpu/user_io` | User IN/OUT #GP recovery | 0 | 0 bytes |
| `cpu/lea` | LEA address-size decoding and execution | 0 | 0 bytes |

The physical LEA result reports 2,361 cases and 45 fetch controls in each
of modes 0 and 1, plus seven refusal/length controls. The output explicitly
says an AMD64 hardware oracle is unavailable on the ARM host; the AMD64
comparison belongs to the separate build/CI evidence.

`cpu/independent-review.json` rechecked all 138 archive members, the exact
dispatcher and binary seals, all stdout against the build audit, and nine
unchanged S34 closure records. Actual `/proc/stat` snapshots show the batch
owner moving from nice 0 to nice 19 and all eight launch-control processes at
nice 19. Those child snapshots precede final ELF exec; priority is inherited.
The exact sealed dispatcher enforces 64 MiB address space, 2 MiB stack,
30 CPU seconds and 60 wall seconds with a two-second TERM/KILL interval.
There is no per-process `/proc/limits` snapshot in this export; the limit
claim comes from the fail-closed `ulimit` chain and retained zero statuses.

All mount snapshots match. Each admission preserves the full 515,072 KiB
CMA pool, gives no active-guest credit, and reserves 128 MiB for the host plus
104 MiB for the control envelope. Minimum remaining general memory after
those reservations was 1,806,143,488 bytes. Swap remained zero.

## RAM offload before S35

S34 was already closed with raw status 3 and end time
`2026-12-19T02:08:47Z`. Its full 62-file archive and complete 134,164,480-byte
COW were rechecked off device. `ram-offload/s34-backup-recheck.json` preserves
every member hash, the original completion and prior laptop/server receipt
references. Command 0134 normally unmounted only the closed S34 COW tmpfs;
the raw receipt reports status zero and the retained offload record path.

The old 59,035,648-byte presenter tar was a duplicate of an existing
165,202-byte gzip archive. Its decompressed SHA256 was checked against the
tar and the gzip was independently rehashed in the repository before command
0135 removed that duplicate tar. Both raw receipts and the exact offload
scripts are retained. The preserved S34 evidence, original guest inputs,
A slot, common IPL and SD were unchanged.

## S35 launched once, with actual process identity

Command 0139 launched the exact sealed launcher once at **13:42:15 UTC /
15:42:15 Kyiv**. Command 0140 checked actual `/proc` state after exec:

| Identity | Value |
| --- | --- |
| Sample | `/run/p0/p1-stock-amd64v1-s35-01/sample-35` |
| Actual runner | PID `24167`, start tick `14055166` |
| Supervisor | PID `23656` |
| Switch boot | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Launcher SHA256 | `811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583` |
| Memory gate SHA256 | `c297e59ab24a1f58d439f27837ccaf947a7b6828dd6d698185d22d4d2dd1a449` |

The actual command line names the native09 runtime and the original kernel,
initrd and compressed root. It retains 1,536 MiB guest RAM, a fresh 128 MiB
COW cap, 8 billion retired instructions, 1.1 million calls, the retired
instruction clock, graphical target, existing input nodes, and native
VirGL output. The final admission preserves CMA and takes no cache or
MemAvailable credit; 34,803,712 unreserved bytes remain after the full
reservations, including the 8 MiB capture reserve. Admission is a capacity
check, not a guarantee against every later memory condition.

At command 0140, actual `ld-linux-aarch6` was running and raw status/end time
were absent. Its first retained sample has 12,011,859 retired instructions,
1,467 calls and 6.103340466 seconds, with accounting-fault zero.

At **13:44:11.993704 UTC**, the bounded HTTP observer validated the same
identity before and after the reads, observed **168,242,666 retired
instructions / 20,542 calls / 104.477472929 seconds**, and saw no terminal
fault lines or raw/end records. These multi-file reads are not atomic.
The original kernel had printed its x87 FXSAVE initialization line.

The native presenter opened `NVIDIA Tegra X1 (rev B) (nvgpu)/integrated`, with
`cpu_upload=0` and `readback=0`, and configured capture for actual PID 24167.
This does not establish guest resource submission or a guest-rendered frame.
No capture signal has been sent in this continuation checkpoint. KDE and
guest-rendered graphics remain unconfirmed. S35 has not yet been observed
past S34's terminal LEA site; the isolated CPU controls do not prove that
the whole guest boot now passes that point.

## Bounded observation and continuation

The detached observer's actual WSL owner was checked at 13:44:24 UTC:
PID `57626`, start tick `8135294`, boot
`099d7ab4-fe97-48db-b7f3-46d2128d2af7`. Its first observation is validated.
The laptop directory is `p0/p1-s35-2645-01/observation-loop-01` under the
existing continuation workspace. The loop reads every 60 seconds, with
240 observations / 14,400 seconds maximum, stopping on the first error or
raw status. HTTP port 26388 exposes selected records with ACL `172.31.0.1`
and TTL 16,200 seconds. The loop does not control the guest.

Root remains the sole physical operator. Read the current serial queue,
observer `owner.json` / `latest.json`, actual PID/start/boot/argv and terminal
records before proceeding. Do not relaunch S35 or restart an uncertain
observer blindly. The published queue is a historical checkpoint and can
advance while S35 runs. Full live source journals remain on the equipment.

## Packet integrity

`checkpoint.json` is a derived index with explicit boundaries; the originals
are in `serial/`, `s35/`, `ram-offload/`, and the two archives. Serial JSON
retains the original CRCRLF and escape bytes. `copied-records.json` maps each
byte-identical copy to its local source and SHA256. `inventory.json` covers
the complete committed packet except itself. No runtime binary or CPU ELF
is embedded in this evidence directory.
