# R68n1 - completed FullMAC scan list adapter

Baseline R68m5 3eb91c88. Continue independent WLAN data processing
while physical UPHY bring-up and R68m3 activation remain unqualified.

Reference: Linux brcmfmac fwil_types.h, struct brcmf_scan_results
and brcmf_bss_info_le:
https://codebrowser.dev/linux/linux/drivers/net/wireless/broadcom/brcm80211/brcmfmac/fwil_types.h.html
The Linux enclosing result fields are host-endian; this API defines
a normalized LE completed list (length, version, count, BSS vector).
This is not a raw escan event or firmware command-response envelope.

New fm_publish_scan_list validates the entire bounded immutable list
and reuses existing v109 BSS, D11AC frequency and WLS1 cache adapters.
Limits: 32 APs, 4096 bytes per BSS, 131084 bytes per list.
Reject malformed lengths, unsupported version, count, trailing
data, duplicate BSSID, invalid channel and stale epoch/sequence.
Failed publication leaves the previous cache unchanged. Empty
completed scans clear it; no claim about partial scans or transport.
Security stays UNKNOWN and active remains false.

Host x86-64, AArch64/QEMU and ASan/UBSan: 584 cases each PASS.
Existing FullMAC regression includes all 65536 chanspecs, 133
truncations and 256 SSID lengths. 73 UI/admin/diagnostic unittest
methods pass. Added scan list test to CI.
ARM Nyx build 539501 bytes, SHA256
ddff83a96409092d865d8c55da55e428e0f99bbdf4b2e8541d668e5f5ce97f68
identical to the staged R68m3 image; no production caller and the
unused adapter is removed by linker GC. Existing RWX warning.
No console contact, firmware activation, or physical WLAN scan.
Actual BCM4356 firmware ABI and transport remain unqualified.
