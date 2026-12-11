# R68d2b2 - pinned firmware manifest

FWM1 is a fixed 152-byte little-endian manifest. First 8 bytes are magic,
version and reserved zeros; 16 board identifier bytes, 4 chip ID, 2 chip
revision, four LE16 PCI IDs, five PCI identity/capability bytes and one
reserved zero; three 36-byte records for firmware, NVRAM and regulatory
data (LE32 length and SHA-256 digest). Decoder validates an independently
trusted SHA-256 pin over the exact manifest bytes, bounds and schema
before publishing a typed R68d2b1 manifest. No self-trust or embedded
default keys. Caller must provide immutable input and authenticated pin.
This is an offline format/verification gate, not a trust provisioning
system or proof that a particular bundle works on real hardware.

Host test links existing OpenSSL libcrypto SHA256, checks the known abc
vector, full manifest/bundle verification, all 1216 single-bit mutations
and 152 truncations, invalid reserved byte with matching digest and
three mutated payloads. No firmware or board data taken from real devices.
Native ARM decoder compiled, no production caller. BDK already supplies
se_sha_hash_256_oneshot (0 means success), which uses the physical security
engine. Do not wire it into this lab: SE ownership, DMA-safe buffers and
hardware acceptance remain open. No new cryptographic implementation.
No live firmware loading, hardware access or network service. Safe R44
unchanged. CI host test linked with -lcrypto; local MSYS links existing
msys-crypto-3.dll because OpenSSL development headers are absent.
