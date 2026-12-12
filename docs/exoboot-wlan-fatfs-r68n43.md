# R68n43 - real FatFs integration on synthetic RAM disk

Parent 00fc4bc0. Compile repository FatFs R0.13c (ff.c and
ffunicode.c) with Nyx configuration and actual WPF1 transaction,
draft coordinator, fs_session and owned_block on a 16 MiB RAM
disk. Host glue supplies allocation, fixed timestamp, graphics
stub and diskio. No physical devices, external image or OS mount.
LP64 host test shim preserves 32-bit LONG/DWORD of target ABI.
No production diskio or hardware changes.

Real filesystem scenarios: format isolated RAM disk, create
directory, save 16 profiles, 16 repeated edits/remounts with
backup readback, USB-labelled ownership contention, conflict,
backup recovery and final flush failure quarantine. All file
handles closed by transaction. Fixture explicitly selects drive
0 and root because WPF1 paths are relative; production binding
must establish this independently. Trailing separator directory
lookup is not supported by the tested f_stat path.

ASan initially found global-buffer-overread at ff.c create_name:
tchar2uni advances past terminating NUL and separator skipping
then reads beyond it. Guard separator loop on nonterminator.
Regression uses exact-sized heap paths and repeated separators.
No broad audit of all FatFs encodings or other code paths.

25 cases per native x86-64, AArch64/QEMU and ASan/UBSan, each
704 read, 222 write and 117 sync callbacks. Visual 27, routes
34, MEAPI 240 (234 pass, six skipped). CI extended. RAM backing
does not prove hardware durability or DMA retirement. No live
SD, Nyx build, console contact or installation. Save button
remains disabled pending physical ownership qualification.
