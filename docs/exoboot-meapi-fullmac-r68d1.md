# R68d1 - FullMAC BSS result adapter

Reference interface: Linux brcmfmac brcmf_bss_info_le in fwil_types.h:
https://codebrowser.dev/linux/linux/drivers/net/wireless/broadcom/brcm80211/brcmfmac/fwil_types.h.html
Version 109 scope cross-check:
https://lists.openwall.net/linux-kernel/2026/09/25/1158
No Linux driver code or firmware imported. The naturally aligned little-endian
v109 layout is a limited candidate; exact firmware layout is not yet verified
on Switch. Explicit offsets avoid compiler packing dependence. Decode immutable
offline BSS records into R68a WLS1 cache via nw_publish. Verify declared length,
SSID/rate counts, unicast BSSID, RSSI range, IE offset and length, TLV framing.
Frequency is supplied by the future qualified chanspec decoder; do not invent
it from a raw chanspec. Signal percentage is an uncalibrated display mapping.
Security remains UNKNOWN and active flag is false until independently verified.
No credentials, association, PCIe traffic, firmware commands or device access.
All records validated before cache publication, with R68a epoch/replay and
duplicate BSSID checks. Maximum 32 APs, 4096 bytes per source record.
Test fixtures are synthetic, not captured firmware output. C host and ARM build
qualify the adapter only. Production code has no caller and linker can omit it.
Remaining work: real PCIe/PHY/DMA qualification, firmware/NVRAM compatibility,
regulatory constraints, transport and captured BSS ABI verification. Safe R44
unchanged; no console deployment.
