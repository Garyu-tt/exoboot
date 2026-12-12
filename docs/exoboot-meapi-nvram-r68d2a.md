# R68d2a - packed NVRAM structural validation

Reference: Linux brcmfmac firmware.c, brcmf_fw_nvram_strip:
https://codebrowser.dev/linux/linux/drivers/net/wireless/broadcom/brcm80211/brcmfmac/firmware.c.html#395
Packed NUL-separated key/value records, extra NUL and 4-byte alignment,
then LE16 word count and its complement. The final token is a structural
length check, NOT cryptographic integrity or board compatibility evidence.
Linux also supports multi-device selection and platform-specific defaults;
this intentionally strict single-device validator does not implement them.
No driver source or firmware imported, no default calibration/MAC/country
substitution. No actual board data, flash, firmware loading or MMIO.

Native C accepts immutable offline blobs <=64 KiB and <=512 nonempty
entries with ASCII key/value subset, rejects ambiguous duplicate keys,
invalid length/token, controls, extra padding or malformed entries.
Only counts are returned; no data is emitted. Limits are reference policy,
not full brcmfmac compatibility. The caller must independently verify
provenance, firmware-chip revision-board match and RF/regulatory data.
Fixtures contain only invented keys. Host tests and ARM object build
qualify structural checks, not live hardware. No production caller.
Next: immutable firmware/board identity evidence and qualified host/PCIe
backend. Safe R44 and console unchanged.
