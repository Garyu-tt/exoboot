# R68n35 - saved WLAN metadata viewer

Baseline 66a78215. Nyx Connectivity / Saved Wireless Networks
reads exoboot/wlan-profiles.cfg on explicit opening, using the
existing SD mount lifecycle. Displays escaped raw SSID, security
classification, priority and requested (inactive) auto-connect.
Missing file, empty list, invalid record and I/O error have
distinct messages. No credential data or identifiers displayed.
No profile editing, radio operation, association, secret lookup
or automatic connection. No startup file read. No file writes.
The viewer does not authenticate the profile metadata.

WPF1 is a preview-only public metadata interchange format:
8-byte header (magic, version 1, count 0..16, reserved zeros);
68-byte records (16-byte network ID, 16-byte credential reference,
32-byte padded raw SSID, length, security, priority, auto flag).
Strict size/field validation, duplicate network ID rejection and
atomic parse; no checksum or authenticated storage claimed.
Open networks require a zero credential reference. Secured
networks require a nonzero reference. References are identifiers,
not passwords, tokens or keys. Do not use metadata to authorize
lookup, association, or guest access.

Host exporter reuses the existing ProfileStore JSON decoder:
python3 tools/exoboot/wlan_profile_export.py profiles.json wlan-profiles.cfg
Output must not already exist. It exports at most 16 networks;
preferred profile and endpoint settings are not represented.
No copy to a physical SD card performed.

Validation: 1626 parser cases each x86-64, AArch64/QEMU and
ASan/UBSan; exporter field and capacity test; 26 visual/source
and 34 route tests; 240 MEAPI tests (234 pass, six skipped).
Nyx devkitARM build 563253 bytes, SHA-256
38d9fc8d79e829b59cad4637daad6d0a88a357d9abe557149df8565c5ff0c078.
Existing unused helper and RWX linker warnings. FAT read path
and physical layout not tested on target. No actual secrets,
hardware connection, installation or activation.
Next: qualify public metadata file I/O and selection semantics;
separate storage trust and WLAN driver work remain open.
