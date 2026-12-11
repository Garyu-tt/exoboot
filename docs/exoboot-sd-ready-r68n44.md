# R68n44 - checked SD readiness and absolute WLAN paths

Parent ec5cb3db. Nyx DRIVE_SD CTRL_SYNC now issues an explicit
SD CMD13 via existing synchronous BDK command transport. Require
initialized SDMMC1, nonzero RCA, card present before and after,
successful command and fresh cached R1, READY_FOR_DATA and TRAN.
Conservatively reject high status/error bits, switch and AKE
sequence errors. No new retry, reinitialization or write command.
Other volumes and bootloader diskio unchanged.
This is a card readiness barrier, not a hardware cache flush,
proof of DMA retirement or power-loss durability. Controller
timeouts and card behavior require physical qualification.

WPF1 primary, staging and backup paths explicitly use 0:/exoboot.
Real FatFs fixture changes current directory to /exoboot and
default drive to 1 after mounting; all WLAN transactions still
target the intended root directory on drive 0.

65552 R1 predicate cases per native x86-64, AArch64/QEMU and
ASan/UBSan. Real FatFs 25 cases on each of these three configs;
mock transaction 78, metadata I/O 15418, visual 27, routes 34,
MEAPI 240 (234 pass, six skipped). CI extended.
Nyx ARMv4T build 568021 bytes, SHA-256
694818f4df4a708c63c2442f096d44235a318bf7745315f55f229b31bc5449e7.
Existing unused helper, misleading indentation and RWX linker
warnings remain. No physical SD command or target activation.
No proof of exclusive filesystem ownership yet; save UI remains
disabled. Next: qualify physical storage lifecycle, including
unmount result and all conflicting access paths.
