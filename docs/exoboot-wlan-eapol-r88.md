# R88 - restricted EAPOL Ethernet envelope

Parent f02cced2. Add bounded Ethernet II encode/decode for WPA2
EAPOL-Key version 1/2, distinct unicast endpoints and exact
payload length, no VLAN, FCS or padding. Encoder supports
in-place payload move; endpoint arrays and output length must
be separate. The decoder supplies a borrowed immutable view.
No claim of valid key message or authenticated radio provenance:
the original supplicant validates the protocol and cryptography.

Reuse the existing upstream supplicant/authenticator laboratory
with full Ethernet envelopes instead of direct EAPOL payloads.
Both endpoints decode before invoking the original state machine.
Existing DHCP/ARP acceptance remains after successful handshake.
No new hardware transport, live MSGBUF routing or real key
installation. All fixtures are synthetic, local memory only.

7620 envelope cases each native x86-64, AArch64 and ASan/UBSan
(22860 runs): all lengths, truncation, address reversal, header
mutations, insufficient capacity, in-place encoding. 80 ARMv4T
handshake scopes and three crypto vector checks PASS. MEAPI
234 passed, six skipped. Extend host and sanitizer build recipes.
Remote CI not verified.

Separate Nyx WLAN candidate ELF retains encode/decode entry
points and passes symbol checks. Text 550240, data 82953,
BSS 2389056 bytes: +616 text relative to R87, no BSS increase.
Normal output/nyx.bin remains unchanged, SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.
Existing RWX and unused helper warnings remain. No production
caller, actual radio or hardware contact, no installation.
