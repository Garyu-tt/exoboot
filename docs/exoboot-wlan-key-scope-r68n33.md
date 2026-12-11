# R68n33 - WLAN key scope reference lifecycle

Baseline bcc9251c. Compose the WCR1 provider callback contract
with R68n32 nonce reservation and a trusted current binding:
device identifier, non-reused dedicated key identifier and epoch.
Check binding before and after reserve and cryptographic operations.
Only one outstanding nonce per scope; consume it before attempting
seal, including rejected arguments. No repeated seal with the same
reservation. Backend failure or binding change revokes and wipes
the scope; no rebind on a revoked scope. Authentication rejection
does not revoke an otherwise valid scope. Output staged until
success and a current binding check.

Backend must atomically enforce the binding in its own operations,
retain exclusive key ownership, and supply rollback-resistant
nonce persistence. Serialized supervisor; no reentry, clone or
live snapshot restore. The reference model cannot prove that a
key is nonexportable, device-bound or never reused. Epoch changes
do not implement key creation, rotation, deletion or old-record
migration. Older records under the same key remain replayable.
No persistent backend or actual device key access.

147 enumerated cases each on x86-64, AArch64/QEMU and ASan/UBSan,
using noncryptographic lifecycle fixtures: identity and epoch
changes, reserve/seal/open failure, authentication rejection,
one-shot nonce consumption, revocation and batch boundaries.
Nonce model 16775 cases, Mbed TLS WLAN 1551 cases, IPMI 260
cases and MEAPI 239 tests (233 passed, six skipped) pass.
CI extended. Next: authenticated storage backend assessment and
end-to-end reference integration with real AEAD and synthetic keys.
No hardware operation, firmware build, installation or activation.
