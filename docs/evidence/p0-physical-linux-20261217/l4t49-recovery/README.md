# Recovered L4T 4.9 boot assets: qualification

This evidence prepares a separate RAM-host attempt on Nintendo Switch Lite. It
does not record a new physical boot, an x86-64 Linux shell, or hardware
qualification of the Exoboot direct path. Working slot A, the shared IPL, and
the existing common L4T firmware remain unchanged.

## Provenance and checks

The source is the preserved Yoda archive
`switch-fat-full-20261107.INCOMPLETE.tar.zst` (86,171,648 bytes,
SHA256 `365450080ec460af58d0c7f91cf3eea118e8167f62a73130cfd2c015ed4585ad`).
The complete archive fails with a premature end / unexpected EOF. Only complete
early regular members were recovered into a new task directory. Each selected
member was read to its declared length, hashed, written separately, and read
back. Kernel, script, and source ramdisk header/payload CRCs passed; all four DT
entry bounds and FDT lengths passed. SKU 2 identifies Vali / Nintendo Switch
Lite. See `recovery-manifest.json` for paths, sizes, hashes, and the explicit
incomplete-archive status.

The recovered kernel identifies itself as `4.9.140-l4t #139`, AArch64. BL33 is
`U-Boot 2024.NX02.b201801`. These belong to the historical Rescue 4.9 line;
the checks here establish file integrity and format, not a new successful boot.

`l4t49-verified-boot-assets.tar.gz` is 10,658,971 bytes, SHA256
`c7527a6d146c405f12222142164c137a6b2b0fdf10d91a075c0f8d65a5437e99`.
It contains BL31, BL33, boot script, DT image, kernel, README, and text evidence.
It excludes the stock initramfs, stock `/init`, common firmware, and historical
Rescue INI. All tar members and the concatenated 30 base64 parts were verified
against the recovered bytes. Root subsequently reported the same archive SHA
and verification of all six boot-asset files after transport to the laptop.
See `transport-manifest.json`; this observation is transport evidence only.

## RAM-host contract

The exact decoded script is in `boot-script.txt`. It loads `uImage`, `initramfs`,
and `nx-plat.dtimg` from `boot_prefixes`, selects the SKU DT, and uses `bootm`.
Its original `echoe  ` line retains two trailing spaces; the byte-exact receipt
is intentionally preserved, including that single `git diff --check` warning.
The replacement initramfs requires a legacy uImage ramdisk header: AArch64
architecture 22, type 3, gzip compression 1, load/entry zero.

`kernel.config` was extracted from the recovered kernel. Initrd/gzip,
devtmpfs, Tegra XUDC, configfs, ACM, and NCM are built in. The retained
`usb-serial-mode-start.sh` documents the stock ACM sequence and `700d0000.xudc`
device. `uart_port=4` adds `usb_logging`; the fresh init must create the gadget
and service `ttyGS0`. The two exact XUSB firmware blobs were separately
recovered for the fresh initramfs; their provenance is in
`firmware-recovery.json`.

The stock `/init` performs `fsck -y`, `resize2fs`, and rootfs updates. It is not
part of the transport package and must not run in this RAM-only attempt.
The fresh initramfs is a separate reviewed deliverable.

`README_CONFIG.txt` and the script establish `r2p_action=bootloader` for return
to the menu and `fbconsole=0` for the built-in display. `fbconsole=1` targets
DP/HDMI/VGA. No overclock or suspend operation is part of the planned attempt.

## Existing SC7 B01 firmware is retained

The protected laptop snapshot reported by root has a newer SC7 B01 file than
the archive. Both are 3,624 bytes and end in `VER7`; their payloads differ.
The archive fuse-version header is 23, while the current SD header is 25.
Exact whole-file and payload hashes are in `sc7-b01-comparison.json`.

The current source path is
`bootloader/l4t/l4t.c::_l4t_sc7_exit_config()` to
`bootloader/hos/pkg1.c::pkg1_warmboot_config()`. For B01, the first word is the
fuse-version threshold. The loader requires it to cover the actual burned
fuses, strips the first and last words, and installs the remaining payload in
the reserved 4 KiB region. A `VER7` footer alone does not establish that
condition or prove equal payloads. The current file is preserved and the live
launch check remains authoritative; no guard is bypassed and no archived
firmware replaces it.
