# Original Ubuntu kernel reaches dynamic userspace through the native loader

The single hosted `reference-native-loader-01` run completes on
2026-12-18 at 06:59:25 UTC. The unchanged original Ubuntu
`6.8.0-151-generic` kernel reaches `/init`, original Alpine APK 3.0.12,
all 16 installed-package entries and the original dynamic BusyBox shell prompt.
This qualifies the optional native Zstd/direct64 ELF loader with an original
stock kernel and a previously qualified diagnostic initramfs. It does not
qualify the full Ubuntu systemd/Plasma rootfs or physical execution.

The existing `02e03f7998de8d60f30e91362af512149d11aa5f` source and all
inputs are held fixed throughout the run. The loader attests the original
bzImage, its declared compressed payload, the byte-identical ELF and its four
PT_LOAD segments. No guest kernel, library or application is patched. This is
a cold boot with no saved CPU checkpoint. `--profile16` is enabled and normal
kernel rodata protection remains enabled.

## Observed outcome and limits

Both original kernel W+X audits finish successfully. Two actual guest watchdog
soft-lockup warnings occur during the expensive page-table audits, at guest
211.298697 and 259.298925 seconds. Their full traces remain in `serial.log`.
Execution continues through both audits, then prints `Run /init as init process`
at guest 265.329320 seconds. The original dynamic userspace then reaches all
completion markers and `skrillex-alpine#`.

The supervisor observes completion and sends SIGTERM only to its owned
software process. Exit status -15 is the deliberate completion stop; it is
not a guest crash, a wall timeout or the physical shell's status convention.
Elapsed hosted execution is 2,820.2888 seconds, with 2,810.740965 child user
seconds. The last sampled progress line is 2,635,789,567 retired instructions
and 324,716 calls; this is a progress sample, not an exact final retirement
count. No new interactive command is sent in this run.

The earlier compressed-entry run used a different CPU source baseline and
stopped at its 3.2-billion-instruction cap. It remains independently preserved;
these runs are not a controlled whole-run speed comparison. Future performance
work should optimize the translator/loader while preserving the stock guest's
checks. Neither a guest patch nor `rodata=off` is needed for this result.

## Exact evidence identities

| Item | Bytes | SHA-256 / identity |
| --- | ---: | --- |
| Original Ubuntu kernel | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Unchanged Alpine03 diagnostic initramfs | 3,833,975 | `fed56e62acb742b060c80f5347e5c50e6cde0516bc6b104e7f9932787d0032b2` |
| Exact runtime tree | — | `9fefbcd032ad1cabdce2a7f17d2cee9ff1999bf4` |
| Hosted native-Zstd reference binary | 300,888 | `e3fc8beb209236037637e44445e5059118aeda2b5ac0dda6cf1a1edf18f399a6` |
| Serial | 24,615 | `deefd34c5617c50014aca715125e5875cce51ae9590487f23688905cb02492cf` |
| Runner | 41,324 | `793af338b7e141ad73d834802f5a51d9b74d1889d72f38668f0cba792ce5f696` |
| Raw archive | 24,634 | `350478e404a7ec587e66a36c4e1683038f40220564aa916603ca98145ede319a` |

`native-loader-stock-init-evidence.tgz` and its regular-file extraction
`native-loader-stock-init/` retain the exact launcher, start/result receipts,
serial and runner. `independent-review.json` checks their hashes and ordered
markers. The raw supervisor's conservative acceptance flags are not rewritten;
the review describes the narrower directly observed hosted success. The remote
directory remains
`/srv/mirbi/memory/projects/p1-a6a743/stock-elf64-loader-01/reference-native-loader-01`.
This completed input is not rerun.
