# R06 — first native ZEPHYR consumer

Tracks #265 and draft #266. Starting HEAD ec319672b28aedac12096c97ea850acf42cef499.

## Native lifecycle

Nyx already initializes Minerva in nyx_init_load_res before GUI startup.
Capture its return status, leave the existing frequency-selection call in place,
then obtain the read-only Erista table snapshot once through the R05 adapter.
Store a copy for the GUI rather than retaining a raw BDK table pointer.
The GUI must label this a startup observation, not live clocks or a validated
operating-point catalog. Failed initialization, unknown SoC and Mariko do not
supply an Erista table. No change to native clock or voltage policy.

## Native control center

Overview now has a ZEPHYR entry, opening a detail window using existing Nyx
widgets. Memory displays the captured table and raw training markers.
Wi-Fi links to the existing cached network view (no scan/association added).
Virtual Disks and System Overview reuse existing native views. No new storage
operation, credentials, network activation or remote-control action is introduced.

Nyx already has MEAPI WLAN/PCIe objects in its Makefile; their presence does
not establish radio readiness or shared runtime service ownership. The GUI
input path uses joycon_poll and has home/cap fields. Existing Capture behavior
takes a screenshot. A future chord implementation must distinguish physical
input from the virtual pad path, arbitrate standalone Capture/Home behavior,
handle press order/release/disconnect, avoid re-entrancy and respect modal
operations. R06 leaves that input path unchanged; the new entry opens from
Overview only. No runtime overlay or MEAPI capability publishing is claimed.

## Visual identity

Original Lucide wind.svg and accompanying upstream license are preserved under
exoboot/zephyr/assets, from tag 0.456.0:
https://github.com/lucide-icons/lucide/blob/0.456.0/icons/wind.svg
SVG blob a6498753d927337d68a41cdaf7b35f54bb7690e8;
license blob 325e8ff0aae2dde3134c1ceed780a11d7bd8f544.
Both files were fetched back and compared with upstream. The SVG is not yet
rendered by Nyx. Approved theme: #8DE1D3 on #11191E.

## Verification and remaining gates

The two changed Nyx source files were fetched back and compared against the
submitted text. Review of pinned source confirmed the initialization order,
Minerva return convention and existing window/row callbacks. No compiler,
CI, emulator, or physical-device result is asserted for R06 in this update.
A complete target build and native UI acceptance are required before merge:
verify Erista success/failure and Mariko unavailable state, opening/closing
nested screens, existing boot and capture behavior, memory/stack impact, and
no change to native settings. Then implement physical Capture + Home activation,
render the preserved icon, and add a supported Mariko provider and shared
MEAPI contract. No Horizon components removed.
