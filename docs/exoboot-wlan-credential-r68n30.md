# R68n30 - offline WLAN credential envelope

Baseline 0cfdf162. WCR1 fixed 164-byte record: 72-byte associated
data header (magic/version/security/SSID length/reserved, network
UUID, credential reference UUID, zero-padded raw SSID), 12-byte
nonce, 64-byte encrypted payload (length, 8..63 printable ASCII
passphrase, zero padding), 16-byte authentication tag.
AES-256-GCM provider contract. Only WPA2-Personal passphrases
supported. No WPA3/SAE, enterprise, raw PSK or open-network secrets.
Caller supplies independently selected network metadata and
trusted synchronous consumer. Authenticate and validate before
release; wipe temporary plaintext. No custom crypto implementation.

Provider must guarantee nonce uniqueness across all seals under
one key, including reboot, and protect the device-local key.
Reference tests use ephemeral OpenSSL keys and RAND_bytes nonces;
not a production nonce allocation or key-storage solution.
Metadata is public. No rollback protection for older valid
records under the same identity/key. No disk I/O, profile-store
binding, real credential, radio operations or firmware binding.

1549 enumerated cases on x86-64/OpenSSL and ASan/UBSan:
all passphrase lengths 0..64, all 1312 single-bit record mutations,
all 164 truncated lengths, changed profile identifiers/SSID,
wrong key, provider failure and authenticated malformed plaintext.
Prior entropy 65869 cases and Mbed TLS 260 cases pass.
MEAPI 239 tests (233 pass, six skipped). CI extended.
No ARM cryptographic test for this envelope yet.
No console contact, Nyx rebuild, installation or activation.
Next: separate pinned Mbed TLS AEAD candidate and nonce/key
lifecycle qualification before any persistent WLAN store.
