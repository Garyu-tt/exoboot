# Native11 physical MOVD qualification and G03 running — 2026-12-19

## Actual transport recovery
Owner authorized continuation and offered reboot. No reboot needed. Windows usbipd remained Attached, WSL /dev/ttyACM0 available, no prior receiver owner. Old serial-11-ncm-wsl queue left intact: 212 sent-once receipts verified against lengths/hashes and transmitted.bin (98667 bytes); 0213 only pending file, 881 bytes, not replayed. One standard guarded receiver launch succeeded at 21:29:43Z in new empty serial-12-native11-g03, WSL PID 117121. No security bypass, no USB force/detach/rebind. Physical serial command 0001 verified unchanged host boot ID 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6, aarch64, previous G02 raw 3/end 19:33:18Z, runner 19183/supervisor 18667/observer 19190 absent.

## Actual native11 physical control
Source eb8e343d44fd297e2dee77eefabb5450288d1913/tree c55520da489697983255c5db4d6cdce1b2e32bf4; builder c7ca0feda86b6cb86e9f4724618ed055da66d092. No rebuild. USB-only pinned artifact server independently sealed sender data; serial 0002 confirmed actual Switch root-owned mode700 files in /run/p0/p1-native11-physical-01:
- linux_direct16 602544 B SHA256 998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5
- x64-sse-scalar-moves 1129776 B SHA256 130c75ea318d30e46285714b51a0ef0ba8cfdba7e53f6c92823ea02f9bfd873e

First wrapper attempt 0003 at 21:31:29Z refused before executing test: BusyBox nice applet absent, raw 127, stdout empty, stderr SHA256 3902fcc9a2e5ec2cd2e7cf511e92b4c22e6a9e1daef8b2588aef0dadd653517a. Retained separately. Second attempt 0004 directly ran exact sealed native AArch64 control with bounded timeout and default scheduling, recorded in /run/p0/p1-native11-physical-01/run-02. Actual start/end 21:31:47Z:
```
Legacy scalar/packed moves USIR PASS cases=8598
Legacy scalar/packed moves AArch64 PASS cases=8598
N11_PHYSICAL_STATUS=0
```
Physical stdout 99 B SHA256 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb, matches previously audited build-control stdout exactly. Physical stderr 0 B SHA256 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855. This is actual Switch ARM execution, not QEMU.

## Full G02 preservation
Fresh explicit BusyBox tar | gzip pipeline after closed-owner validation, command 0006, new export-final-02, no old queue replay. Complete sample-g02 archive 394933 B SHA256 c55f02353ac581e62caacf1924adab309697f3f2c689c98c4f7e8b1ba66ee6b1, transferred to laptop p0/p1-g02-prep-2645-01/g02-final-02.tar.gz, verified gzip and 59 members, all 12 prior exported file hashes/lengths agree. Includes partial capture files and FIFO metadata; no successful capture inferred.

## G03 live
Launcher is the G02 launcher adapted only for new predecessor, physical control/identity and native11 pins, new sample directory. The diagnostic initrd and guest scripts are unchanged. The CRLF staging draft failed local syntax check; a distinct LF file was verified before transfer. Physical launch_stock_gpu_g03.sh 10134 B SHA256 e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463, retained in commit 48e207ccf061f7c220c92dcb573a2d5132d330a6. Physical preflight 0007 passed all seals, general memory margin 30856 KiB. Command 0008 launched exactly once. Sample /run/p0/p1-stock-gpu-g03-01/sample-g03. Start 2026-12-19T21:35:29Z; physical runner PID 24731/start tick 16894479, supervisor and launcher 24200, memory observer 24738. Final admission general_free_KiB 2045792, required 2015232, margin 30560. Same boot ID. At 21:35:41Z command 0009 verified actual live ld-linux argv byte match, original native execution, 20029435 retired / 2446 calls, final=0 accounting-fault=0, no raw/end. Kernel and compressed read-only stock root retain G02 seals; 1536 MiB RAM, no COW, all CMA preserved, unchanged GPU output 720x1280:90 (orientation remains unresolved). Do not restart.

Read-only USB HTTP allowlist staged 0010 and started 0011, physical server PID 24800, endpoint 172.31.0.2:26403. Bounded WSL observer started once 21:37:14Z, actual PID 117525/start tick 10973573, WSL boot 099d7ab4-fe97-48db-b7f3-46d2128d2af7, 60s / 245 observations / 14700s max; stop on first error or terminal status, never controls guest. Observer source SHA256 1ff599261ea7808591095c64ed40d53ff5110b0f574891171e4d5a5041280f9b. First validated observation 21:37:14.798713Z: retired 160224676 / calls 19563 / elapsed 94.208651787s; accounting-fault=0, no fault/raw/end, serial original kernel FPU init. HTTP reads verify stored identity before/after, not atomic and not independent process liveness evidence.

Laptop p0 root Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0; new serial-12-native11-g03 (last sent 0011 at this checkpoint); p1-g03-prep-12-01/observation-loop-01/latest.json. Read fresh queue, ownership, observations and live process identity before further actions. G03 must reach actual guest prompt and readiness completion before Xorg. Guest diagnostic script names and G02 nonce/markers remain unchanged in original cpio; do not use prior G02 host sender with stale PID. No Xorg, graphical client, panel frame, KDE or guest accelerated 3D yet established for G03. No SD, slot A, IPL, stock Ubuntu or library modifications; no new ChatGPT automation.
