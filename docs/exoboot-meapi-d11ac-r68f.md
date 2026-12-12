# R68f - explicit Broadcom D11AC channel qualification

Source references (ISC, Broadcom Corporation):
- Linux brcmu_d11.h, channel specification masks and bandwidths:
  https://codebrowser.dev/linux/linux/drivers/net/wireless/broadcom/brcm80211/include/brcmu_d11.h.html
- Linux brcmutil/d11.c, D11AC control-sideband translation:
  https://codebrowser.dev/linux/linux/drivers/net/wireless/broadcom/brcm80211/brcmutil/d11.c.html
- Linux v6.12 brcmf_bss_info_le v109:
  https://github.com/torvalds/linux/blob/v6.12/drivers/net/wireless/broadcom/brcm80211/brcmfmac/fwil_types.h

Adapt the wire layout and control-channel arithmetic; no Linux kernel driver
or firmware imported. Explicit D11AC mode only, not an inference of the
firmware IO type. Common 2.4/5 GHz 20/40/80 MHz channel plans; rejects
160/80+80 MHz, narrow, unrecognized bands, unsupported channel plans and
out-of-range sidebands. This is a conservative decoding subset, not a
regulatory approval to transmit. 4.9 GHz and newer 5 GHz channel plans
are not supported in this revision.

fm_publish_d11ac derives frequency from the immutable BSS v109 chanspec,
rejects disagreement with a nonzero supplied frequency or control channel,
then uses existing atomic WLS1 publication. wc_import_d11ac retains all
platform, PCI, manifest, and bundle checks before explicit D11AC decode.
Legacy API unchanged; no production caller or verified firmware ABI.

Host: all 65536 chanspec encodings, 105 accepted, known vectors, mismatch
and atomic cache rejection; prior FullMAC tests PASS. Integrated WLAN
capture tests PASS with actual OpenSSL SHA-256 (MSYS installed DLL).
ARM Nyx build PASS, 524041 bytes; existing RWX segment warning.
No hardware PCIe, firmware load, scan, association or radio test.

Physical MEAPI USB read-only acceptance: Windows USB 1209:0001 OK,
two MEAPI ACKs and authenticated MA_INFO Revision=37 Route=5
PointerSamples=0 PowerAllowed=1. Existing host dependency directory used.
No staging, activation or reload: prior R37 activation denial and
non-atomic FAT32 fallback remain unqualified. Safe branch e9d6a429
unchanged. R68f is not installed on the device.
