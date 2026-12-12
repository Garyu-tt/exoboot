# R68n26 - offline IPMI password verifier contract

Baseline ddf4d2f4. Versioned 96-byte IPV1 record: magic/version/
algorithm/reserved, LE iteration count 600000, 16-byte salt,
32-byte verifier, canonical 33-byte account name, reserved zeros.
Fixed bounded parameters; reject malformed records before KDF.
Password policy matches R68n21 (12..64 printable ASCII). No password
in the record. Constant-work comparison loop and volatile temporary
buffer wipe; no claim of verified machine-level constant time.
Provider must supply qualified CSPRNG and PBKDF2-HMAC-SHA256;
no custom KDF or random implementation. PBKDF2 work factor follows
OWASP's PBKDF2 recommendation; Argon2id remains preferable when
supported. Target latency and memory must be benchmarked.
https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html

Host OpenSSL PKCS5_PBKDF2_HMAC and RAND_bytes tested with synthetic
passwords only. Fixed-salt vector generated with Python hashlib
matches OpenSSL output; random-salt round trips, wrong password/
account, provider failure and malformed record checks. AArch64
QEMU uses a noncryptographic fixture to test the portable contract
only; no ARM cryptographic provider qualified.

Record itself is not authenticated, encrypted, rollback-resistant
or bound to a device. Must use trusted storage with access controls
and qualified local provisioning before any real credentials.
No persisted record, no actual account, no network listener or
authentication session. Never use this verifier for WLAN secrets:
WLAN needs separately protected recoverable credentials or a
qualified protocol-specific derived key, with device-bound storage.
No production call sites, firmware build, hardware contact or
change to existing access. Next: qualify storage trust and a
target-compatible vetted cryptographic provider.
