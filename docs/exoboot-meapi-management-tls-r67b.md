# R67b - mutual TLS qualification in MemoryBIO

Reuse Python ssl/OpenSSL TLS 1.3, not custom cryptography. Dedicated in-memory
lab only: no sockets or listeners, no access to USB, WLAN or physical Switch.
Ephemeral test CA and server/client certificates are generated in temporary
directories and removed by tests. Server requires a validated client
certificate, certificate fingerprint pin mapped to an allowlisted principal,
TLS 1.3, explicit ALPN and non-resumed handshake. Client verifies the server
certificate and hostname. Only two single-byte read operations: H health,
N network. Responses are bounded length-prefixed JSON. Invalid opcodes,
authorization revocation/expiry and TLS errors close the policy session.
No power, input, update, credentials or arbitrary commands.

Eight test cases exercise actual TLS handshakes and encrypted in-memory
request/response, missing client certificate, valid but unpinned certificate,
wrong ALPN, disabled client verification, invalid operation, lease expiry,
and revocation. This is a lab transport, NOT real IPMI over Wi-Fi. The
management-only evidence is limited to the synthetic dedicated channel;
physical isolation and production certificate provisioning remain open.
The lab driver must discard the BIOs when a session closes. No claim of
production framing, socket handling, concurrency, or resistance to DoS.
CI requires OpenSSL CLI; local tests skip if TLS 1.3/CLI unavailable.
Next: R68 hardware-independent qualification of backend dependencies and
native integration plan, not remote physical device deployment.
