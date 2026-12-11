# R68a - native WLAN scan interface

Source audit: BDK contains PCIe clock/reset identifiers, PCIe power rail,
IRQ identifiers, Wi-Fi enable/reset pinmux and calibration metadata, but
no PCIe host controller or WLAN driver. L4T setup does not implement a
preboot FullMAC backend. No register writes or hardware probing added.

Native C module in bdk/net, compiled to an ARM object in Nyx's build. The UI truthfully reports
that the physical driver is unavailable. WLS1 scan snapshot format is
16-byte header (magic, version, count, two zero reserved bytes, epoch
LE32, sequence LE32), then at most 32 fixed 44-byte records (BSSID 6,
raw SSID length 1, security enum 1, frequency LE16, signal percentage,
active flag, SSID 32 zero-padded). Hidden and non-UTF8 SSIDs are allowed.
No credential or physical address fields. Reject malformed length,
duplicate BSSID, non-unicast BSSID, invalid field, multi-association,
stale epoch and replay. Atomic validation before publication; trusted
local producer must provide immutable buffer, serialized calls, new
epoch before sequence exhaustion. 30-second wrap-safe cache age assuming
regular polling within one clock wrap. No packet ingress or external
input hook in Nyx. No data cache instance allocated in the production UI.
Host C fixture exercises maximum count, truncations, invalid fields,
atomic preservation, expiry, wrap, replay and owner epoch. CI added.

The parser is an integration building block, not a PCIe or radio driver.
No device changed; real backend, power/clock/UPHY/PCIe qualification,
DMA/firmware/NVRAM and native guest adapters remain open. Safe R44 unchanged.

## Build acceptance
Host C test PASS; all 179 Python MEAPI, 25 route, 5 visual and 3 Node tests PASS.
ARM full build PASS. Nyx 524041 bytes (+128 vs R61), SHA256
c561de0c583d988198643f2dc550f04f36fff24e07ed3fca147dbb1f3db5cc14.
Symbol audit: ARM object contains nw_reset, nw_publish, nw_count, nw_platform_status.
Only nw_platform_status is retained by the production linker; unreferenced
cache routines are garbage-collected until a real driver consumes them.
Existing unused-function and RWX segment warnings remain. UI was not
observed on hardware. No activation or deployment performed.
