# R76 - upstream WPA supplicant reuse qualification

Parent 16b25e87. Download official wpa_supplicant 2.11
https://w1.fi/releases/wpa_supplicant-2.11.tar.gz
SHA-256 912ea06f74e30a8e36fbb68064d6cdff218d8d591db0fc5d75dee6c81ac7fc0a.
BSD license, retained in the upstream archive. No source modification
or vendoring. Reproducible host build checks the pinned archive and
existing Mbed TLS 3.6.8 source commit before building. Driver NONE
and L2 packet NONE: no radio, no interface creation or daemon launch.
Directly link upstream objects to host test, run upstream module suite
including SAE vectors and RSN and cryptographic checks.

Use existing WCR1 authenticated decryption (Mbed TLS AES-GCM)
and upstream PBKDF2-SHA1 for a public IEEE example. Derive the WPA2
PMK in the fixture only; verify against known vector, reject all 164
single-byte record mutations and mismatch of SSID, wipe temporary
material. 166 cases PASS plus upstream module suite, native x86-64.
No actual Wi-Fi credentials or real network used. Host OpenSSL 3.5.5.
Initial link failures resolved by enabling dependencies of upstream
module tests, then utility test failures resolved with test-password
and IPv6 support. The extra EAP/HS20 configuration is for the test
suite, not a proposed minimal embedded build.

Existing credential codec supports WPA2 personal only; SAE vectors
do not mean the WPA3 credential backend or association is complete.
No full on-air WPA2 handshake, EAPOL transport, key installation,
protected port or embedded runtime built. POSIX/event loop and
OpenSSL dependencies still require an appropriate target port or
qualified firmware-offload backend. No actual hardware changes,
Nyx rebuild, or activation. No upstream binary committed.
