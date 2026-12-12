# R65 - shared network profile snapshot

One versioned, bounded non-secret metadata snapshot for the reference
Network Fabric, with stable provisioned UUID identity independent of SSID.
SSID bytes are preserved as canonical hex, not assumed UTF-8. Security,
preferred network, autoconnect preference and priority are shared.
Each network and forwarding mode has independent IPMI/Horizon/Windows/Linux
IPv4 profiles. Duplicate static addresses in the same mode are refused.
Selection only sorts IDs already verified by a future trusted backend;
SSID equality alone never qualifies a network. No automatic association.

Protected networks carry only a canonical opaque UUID reference to a
future credential provider, not passwords, keys or enterprise credentials.
No secret provider, secret lookup or migration is implemented.
The reference file is non-secret metadata, not an encrypted vault.
It can contain private SSIDs and IPs; an owner-controlled directory is
required. No default path or real profile is created. The summary excludes
credential references. Strict schema rejects unknown fields and duplicates.
Single writer uses temp file, flush/fsync and atomic replacement; this
does not guarantee directory durability across unexpected power loss or
provide multiwriter concurrency. Installation stages all profiles and
requires a detached in-memory Fabric. No live IP or radio changes.

Validation uses synthetic records and temporary files only. Roundtrip,
same-SSID identities, mode/role independence, restart, invalid inputs,
atomic replacement failure and selection policy are covered.

Next: R66 virtual WLAN interface, then guest adapters and real backend
qualification. R67 management endpoint requires an authenticated isolated
service boundary. No physical console changes or firmware build in R65.
