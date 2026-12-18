# Existing ARM64 host networking on the physical Switch

This packet continues P1 using the existing native Linux network stack. It
contains no new wireless driver, no x86 radio emulation and no guest changes.
The existing ARM64 L4T `4.9.140-l4t` host now exposes `wlan0` through its
original `brcmfmac` module. Original Ubuntu ARM64 `wpa_supplicant` 2.10 starts
with the standard nl80211 backend and answers `PONG` through its control
socket. The observed state is **DISCONNECTED**: association, host DHCP/DNS,
HTTPS and physical guest networking have not yet passed.

## Original driver and firmware

The already preserved S27-compatible candidate archive is reused without
rebuilding any module. Its SHA-256 is
`2b5474f95bb8f4730469b800b06d16f5c9f6a7f748c40057685bf8a6bef46a7d`.
Both module loads finish with exit zero. The actual host dmesg identifies
BCM4356 revision 3 on PCI device `0000:01:00.0` and firmware
`7.35.252.108 (c216b7c)`, FWID `01-65333037`.

| Original file | SHA-256 |
| --- | --- |
| `brcmutil.ko` | `43d16edbcd2361796fb9063697c77d0d530b7d702b19c051edf467e59eea4e29` |
| `brcmfmac.ko` | `c58354b5914ba63814197f2a52f77610ffebb25fddf67ba216ba2a1d4abbf6e9` |
| `brcmfmac4356A3-pcie.bin` | `32a16e7b4391ccd248d3677c17cde940f398aaaaa6163571fcbff2bbee026ade` |
| `brcmfmac4356A3-pcie.txt` | `89abb8c236dca64e0cbfa79e9b3937c8b6b93230532ea174032831bae45d6f0c` |

The matching vermagic is `4.9.140-l4t SMP preempt mod_unload modversions aarch64`.
The existing firmware-class path is retained; only the original `brcm/`
firmware files are added to that RAM tree. GPU firmware is not replaced.
All work stays under `/run/p0/p1-a6a743`; no SD filesystem, A slot or accepted
S27 artifact is written. The original candidate and transfer remain preserved.

## Private original userspace closure

`tools/p1/prepare-native-network-tools.py` verifies signed Ubuntu Jammy,
Jammy-updates and Jammy-security ARM64 indexes, then verifies each selected
original `.deb` by its signed size and SHA-256. The existing verified Ubuntu
gpgv/loader performs verification when the VM has no host gpgv executable.
The pinned Ubuntu archive signer is
`F6ECB3762474EDA9D21B7022871920D1991BC93C`; it is distinct from the CD-image
signer, as documented by [Ubuntu](https://documentation.ubuntu.com/security/software-integrity/image-verification/).

The recipe extracts original ELF files without installing packages, running
maintainer scripts or starting services. `select-native-network-runtime.py`
selects the dependency closure for `wpa_supplicant`, `wpa_cli`,
`wpa_passphrase`, the private loader and normal NSS support. The selected
runtime contains 24 original ELF files from 17 packages. The verified source
cache contains 19 packages; the larger intermediate closure is preserved.
`wpasupplicant` is the original `2:2.10-6ubuntu2.4` package, SHA-256
`b3f5014f8cb10b0333fa8f9ded7c7cc9993da1660694e4e9258166fba2b6dd67`.

The VM and laptop independently materialize the byte-identical selected
archive: 6,689,267 bytes, SHA-256
`d1842184375c0e7212c15c4f143fc84269b20c1a8ee98e5dc5425ea71e0a6361`.
Its canonical manifest is
`3f0d8753e1f0414bc144b6e05405e6fcca2b9d625e8d04fed3dcf526b8834212`.
The laptop materializer checks every selected package and ELF again. It
normalizes only the manifest's text-transport CRLF to LF and verifies that
canonical hash before use. No ELF bytes are transformed.

Actual `qemu-aarch64 -cpu cortex-a57` controls run both original executables
with their private loader and `-v`, and exit zero. These narrow loader/version
controls precede the physical execution and do not claim a wireless link.

## Physical control and evidence

The exact archive is transferred once through the existing COM3 capture
queue and verified before extraction to `native-network`. Its private loader
executes the original `wpa_supplicant -v` on the Switch. A new empty RAM
configuration then opens only the native `wlan0` nl80211 backend. No network
profile, PSK or other credential is read or supplied. `wpa_cli ping`, `status`
and `get_capability key_mgmt` exit zero; `status` reports `DISCONNECTED`.
The daemon's empty configuration, PID, output and return codes are preserved.
BusyBox's existing `udhcpc` is available for the later association/DHCP stage.

The guest-facing direction remains standard VirtIO Ethernet with native
libslirp/host sockets. A functioning host control socket does not demonstrate
that guest path. The separate hosted guest DHCP/DNS and unresolved HTTPS
instruction boundary are documented in `../p1-network-20261218/`.

| Preserved packet | Bytes | SHA-256 |
| --- | ---: | --- |
| `native-network-preparation-evidence-01.tgz` | 621,402 | `8b0f898c805deb61962d61e1c35a00905487eae39b15ae872a4df7ff299e2258` |
| `native-network-laptop-evidence-02.tgz` | 1,122,285 | `e5b1f982fa43f3719fa55f6b48e97a0b98744c8447ab054c0546fe9d14826c9b` |
| Physical empty-profile packet, inside the laptop archive | 529,253 | `9c48443184d93dde8e28dfa9b4dc2cc7fe6a9131ccb3e57d788e6aa4d63fb176` |

Readable receipts and logs are under `preparation/`, `laptop/` and `physical/`.
The preparation archive additionally retains signed InRelease metadata,
verification keyring and hashes for omitted original package/runtime binaries.
The laptop archive retains the original export bytes and every exact archive
part receipt. The larger complete transport-command archive remains on the
laptop, with its identity recorded in the compact archive manifest.

Earlier preparation failures are retained: missing VM gpgv; initial use of
the wrong CD-image signer pin; omission of tools installed under `/sbin`;
an interrupted partial copy; a short-lived background WSL wrapper; and the
manifest text-transport checksum refusal. The final recipe fixes the specific
packaging/transport causes and keeps verification enabled. A control request
that omitted the required `get_capability` argument is also preserved; the
later explicit `key_mgmt` request succeeds. None of these records is promoted
to a connection or guest-network result.
