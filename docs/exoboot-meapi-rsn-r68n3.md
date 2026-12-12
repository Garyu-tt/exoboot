# R68n3 - advertised RSN classification

Baseline R68n2 ffa67496. Reference selector definitions and RSN
field layout:
https://code.googlesource.com/linux/torvalds/linux/+/0cb552aa97843f24549ce808883494138471c16b/include/linux/ieee80211.h
https://android.googlesource.com/platform/external/wpa_supplicant_8/+/master/src/common/wpa_common.c

Add a conservative display-only classification to the existing
v109 BSS adapter. Supports explicit single CCMP group and pairwise
suite, single PSK, 802.1X or SAE AKM; SAE requires both MFPC and
MFPR. Requires privacy capability and exactly one RSN IE, no
legacy WPA IE. Parse optional capabilities, PMKID list and supported
group management cipher with bounds checks. Incomplete or unsupported
RSN bodies, duplicate RSN, mixed AKM and conflicting capabilities
remain UNKNOWN. Malformed outer TLV framing still rejects the BSS.
No open-network inference, association, authentication, credentials,
cryptographic negotiation or firmware commands. WPA3 label is a
limited advertised SAE/PMF profile, not certification. PMF is
checked internally, not exposed as an independent cache field.

BSS, completed scan list and ESCAN reuse classification; latest
valid duplicate observation wins. Cache format and enum unchanged.
Tests 65569 counted cases each on x86-64, AArch64/QEMU and ASan/UBSan.
Includes exhaustive 256 AKM selectors x 256 low capability values,
truncated RSN bodies, mixed profiles, optional fields and publication.
FullMAC/D11AC, 584 scan-list and 192 ESCAN regression cases pass;
73 UI/admin/offline diagnostic unittest methods pass. Added CI test.
ARM Nyx build 539501 bytes, SHA256
ddff83a96409092d865d8c55da55e428e0f99bbdf4b2e8541d668e5f5ce97f68
identical to staged R68m3; unused parser removed by linker GC.
Existing unused-function and RWX linker warnings remain.
No target contact or activation. Physical WLAN and firmware ABI
remain unqualified; R68m3 activation remains unconfirmed.
