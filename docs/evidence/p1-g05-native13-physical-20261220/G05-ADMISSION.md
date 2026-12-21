# Physical Native13 controls and G05 memory refusal

## Outcome on December 20, 2026

**No guest process started in G05.** The supervisor exited with
`G05_REFUSED final_memory` on the existing Switch Lite boot. The
[closure](g05-closure.json) includes the observed sizes and SHA-256
values of seven preserved RAM files. The deficit was 168 KiB. Command
0065 was used once and the sample is closed.

| Switch observation | General free KiB | Margin above 2,023,424 KiB |
| --- | ---: | ---: |
| 0059 before transfer | 2,028,016 | 4,592 |
| 0060 after transfer | 2,024,216 | 792 |
| 0064 preflight | 2,023,428 | 4 |
| 0065 launch and saved admission | 2,023,520 | 96 |
| 0066 saved final admission | 2,023,256 | −168 |

General free is MemFree minus CmaFree. SwapTotal was zero. This check
reserves free CMA, 1536 MiB guest RAM, 8 MiB disk backend, 280 MiB
startup or graphics, 128 MiB host, 8 MiB capture and 16 MiB evidence.
The detached supervisor returned a new PID, 17631. The wrapper's zero
exit covers this handoff only. The final gate executes before capture
directory creation and entry into runner(). At 04:25:22 UTC, 0067 verified
the absence of that supervisor and recorded the complete directory list.
No start.utc, runner-pid, argv.nul, input FIFO, serial.log or runner.log
existed. The earlier G04 process was already gone. There was no guest
input, Xorg attempt, frame request or renderer result from G05.

## CPU controls preceding the refusal

The native AArch64 control programs ran directly on Switch in dedicated
RAM directories. Each remote file had owner 0, mode 0700 and the audited
local size and digest. Receipts for 0061 through 0063 recorded the
following exact outputs by digest in the [physical pins](g05-native13-physical-pins.json).
All three stderr streams were empty. Times below come from the console.

| UTC | Command | Physical result | Status |
| --- | --- | --- | ---: |
| 04:22:24–04:22:25 | 0061 | MOVD/MOVQ and packed scalar moves, 8598 cases per USIR and AArch64 path | 0 |
| 04:22:33 | 0062 | TLS CALL rel32, 64-bit return, prefix limits and precise restart on both paths | 0 |
| 04:22:43 | 0063 | XMM half stores, 4726 cases per USIR and AArch64 path | 0 |

The new store semantics thus have a physical ARM64 regression result.
Reaching the original failing instruction while running Ubuntu and
observing successful continuation remains a separate milestone.

## Build and verification

The Native13 driver ran from 04:04:07 to 04:21:39 UTC in WSL. Its
[launcher](launch_stock_gpu_g05.sh) checks the released executable,
all three controls and their stored status and streams. Independent
local verification covered the 147 original ordered commands, 37
expected negative outcomes, 294 streams, eight unchanged library entries,
three additional pairs of controls and the complete archive. A separate
25-case QEMU CLI check passed, including three accepted large-budget
configurations with an eight-instruction test.

| Record | SHA-256 |
| --- | --- |
| Source admission | 9f13a7242f0eaf47343d8297a5098bd48ce7d5787479c2c98dca19662f4af7ac |
| Driver audit | fe360a63edc4a027c3a23aece4e03b7ad755a2f72154074942753ec2aa32e042 |
| Independent package audit | b9cf688f5068c903467b18b2d9c6ffde5a5961870762c456e49e49a8af3cba76 |
| Packaged archive, 7810692 bytes | 03367548843974d61576366fa5cffd02662c8e57dd41a3d225288bb89e72156b |
| Local CLI report | ec3e6afd092d862ad8b9cd08a2e1c0ae03d9f984fec0d209c2ea1474ce608337 |
| Physical pins | 437ed85e3a59066089ea8645293f867273daa2f625929177ec2564d349afa617 |
| Closure | e8e76e4bc77566c982fc38d2cff77ae5ea35193692532e6cb76fdd5410f73993 |
