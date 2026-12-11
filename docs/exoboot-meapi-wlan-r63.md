# R63 - Linux WLAN adapter, physical backend qualification

Reuse Linux brcmfmac PCIe FullMAC support and NetworkManager before
attempting a freestanding driver. Public upstream reference sources:
- https://wiki.switchroot.org/wiki/linux/linux-features
- https://github.com/torvalds/linux/blob/master/drivers/net/wireless/broadcom/brcm80211/brcmfmac/pcie.c
- https://github.com/torvalds/linux/blob/master/drivers/net/wireless/broadcom/brcm80211/brcmfmac/Kconfig
- https://gitlab.com/switchroot/android/proprietary_vendor_firmware/-/blob/main/README.md
- https://networkmanager.pages.freedesktop.org/NetworkManager/NetworkManager/nmcli.html
- https://github.com/CTCaer/switch-l4t-platform-t210-nx/releases

BCM4356 is supported by PCIe brcmfmac; Switchroot board firmware includes
a PCIe NVRAM profile. Some older Switch hardware may identify differently.
Do not infer an individual console's exact revision or working PCIe link
from those sources. Board-specific PCIe/UPHY, clocks, power, DMA, firmware,
NVRAM, regulatory constraints and license must be qualified separately.
No firmware binaries copied or extracted.

Implementation: LinuxWlan uses the explicitly selected interface and
existing NetworkManager, not a second radio owner. Cached scan is default,
optional explicit rescan uses the documented nmcli operation. Returns
BSSID, display SSID, MHz, signal percentage, security description and
association flag. SSID is display text (not a raw 802.11 octet string),
percentage is not RSSI dBm, association is not internet reachability.
Strict escaped record parsing, bounded records, timeouts, no shell,
no elevation, no credentials, no connection or routing changes.
The adapter is not exposed through the existing browser or USB API.
It is intended for a cooperative Linux test environment only.

This is source-level integration with an existing Linux backend, not a
preboot BCM4356 driver. No physical radio queried, NetworkManager process
started, or console modified. Mock runner tests cover real-format records,
escaped delimiters, hidden names, limits, invalid fields and error handling.
Next: qualification in a separate Linux test environment, then shared
connection/profile control and packet data plane; bare-metal work requires
verified platform resources and a suitable driver port. R62 ownership
contract remains a prerequisite. Safe R44 unchanged.
