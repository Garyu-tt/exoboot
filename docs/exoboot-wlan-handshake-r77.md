# R77 - upstream WPA2 handshake in memory

Parent e8e20ea7. Extend pinned wpa_supplicant 2.11 host build
with CONFIG_AP and NEED_AP_MLME to link original authenticator
and supplicant state machines. No changes to upstream sources.
Driver NONE, L2 packet NONE. No interface, daemon or radio.
All EAPOL messages exchanged via bounded in-memory queue.
Use public IEEE example credentials. Actual upstream PMK/PTK
derivation, MIC verification, GTK transport and EAPOL state
transitions. Key installation is a simulated callback, not a
driver operation. Verify equal PTK on both peers, one station
PTK and GTK install, authenticator PTK and authorization, and
exactly four EAPOL messages for success. Wrong PMK and modified
message 3 must not authorize or install keys. In the fixture,
only completed handshake advances the existing network session
to ADDRESSING; failure moves it to DRAINING. This is not a
production association adapter or independently qualified
hardware evidence. No real network or captured packets.

Reproducible R76 script and existing CI extended. Clean build,
upstream module suite and WCR1-to-PMK 166 cases PASS. Three
handshake scenarios PASS on native x86-64 with OpenSSL 3.5.5.
Initial missing AP dependency and changed receive signature
resolved without upstream patches. No ARMv4T port, WPA3 live
handshake, actual protected data path, PCIe/DMA provider or
hardware key installation. Nyx not rebuilt or installed.
