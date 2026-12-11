# R68j - Nintendo Switch PCIe board reference profiles

Source: CTCaer/switch-l4t-platform-t210-nx, pinned commit
cf785c4c176499b301170d79fe57b77f365b73cd:
https://github.com/CTCaer/switch-l4t-platform-t210-nx/tree/cf785c4c176499b301170d79fe57b77f365b73cd/kernel-dts

Reviewed tegra210-odin-common.dtsi (PCIe and XUSB nodes) and
tegra210b01-nx-common.dtsi (PCIe and XUSB nodes) under nx-platforms.
The B01 Odin, Vali and Fric DTS include the B01 common file.

| BDK board | SoC | WLAN UPHY lane | USB3 lane | XUSB mux mask |
| --- | --- | --- | --- | --- |
| Icosa | T210 | 0 | 6 | 0x60 |
| Iowa | T210B01 | 0 | 5 | 0x32 |
| Hoag | T210B01 | 0 | 5 | 0x32 |
| Aula | T210B01 | 0 | 5 | 0x32 |

WLAN is on PCIe port index 1 (DTS pci@2,0) in both common files.
The XUSB mux mask is deliberately conservative: includes unused lanes
configured for XUSB as well as the physical USB3 lane. USB2 is a separate
pad (usb2-0). Do not infer live lane ownership from the DTS.

BDK board detection reuses hw_get_chip_id and fuse_read_odm(4) bits 19:16,
as in fuse_read_hw_type; unlike the existing fallback it rejects unknown
B01 subtypes. T210 uses a reference Icosa profile, not a physical PCB
revision identification. Results leave the caller's output unchanged
on unknown/mismatched input. The Management page displays the reference
WLAN/USB3 routing, and continues to report WLAN unavailable. No board or
PLL verification bit is asserted and no lease is acquired automatically.

Acceptance: all 256 chip/subtype combinations, 4 accepted profiles on
both host and AArch64/QEMU; R68i regression passes on both. ARM Nyx build
525577 bytes (+480); pr_phy_board_profile and pr_bdk_board_profile
retained in linked ELF. Existing unused-function and RWX warnings remain.
No physical firmware update, USB session test, PADCTL/PLL writes or SD/NAND
changes. Next: read-only live mux/PLL evidence, separately for each SoC.
