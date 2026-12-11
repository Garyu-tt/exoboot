# R68n2 - offline FullMAC ESCAN accumulator

Baseline R68n1 193e3070. Reference Linux brcmfmac fwil_types.h
(brcmf_escan_result_le) and cfg80211.c (partial scan handling):
https://github.com/torvalds/linux/blob/master/drivers/net/wireless/broadcom/brcm80211/brcmfmac/fwil_types.h
https://github.com/torvalds/linux/blob/master/drivers/net/wireless/broadcom/brcm80211/brcmfmac/cfg80211.c

Normalized little-endian partial result header (length, version,
sync ID, BSS count) and exactly one v109 BSS. Version supplied by
the capture adapter. Terminal success/abort and session identity
are normalized by that adapter, not decoded from raw firmware
events. No firmware commands, transport or physical scan.

Bounded accumulation of 32 APs; latest valid duplicate BSSID
observation replaces the previous one, with known SSID preserved
on hidden beacon. Session epoch, sequence and sync ID must match;
stale events ignored. Malformed current events, timeout (30 seconds,
wrapping monotonic time), capacity overflow or abort discard the
pending scan, retaining published cache. Only explicit success
publishes the complete snapshot. Caller must serialize access and
establish unique event identity; no automatic event provenance.
Security stays UNKNOWN. No association inference.

192 counted test cases each on x86-64, AArch64/QEMU and
ASan/UBSan; synthetic fixtures. One initial malformed test
incorrectly treated absent optional control channel as invalid;
corrected fixture to conflicting channel. CI includes test.
Physical WLAN and R68m3 activation remain unconfirmed.
No console access or firmware activation in this revision.
