# Trace and remote framing R01 (#11, #13)

Portable bounded 64-record boot trace with explicit oldest-first V1
serialization, no heap use, no arbitrary strings/pointers and no hardware
writes. Caller supplies timestamps and serializes access. It is not yet
persistent or bound to boot stages, and has no integrity protection.

Remote R01 only defines outbound header framing for hello, opaque framebuffer
chunks and trace export. Validates known type/version/length and complete
packet extent before returning metadata; no implicit action, allocation or
input/control messages. No USB endpoint, authentication, video encoding or
remote client is implemented. Do not transmit without explicit user opt-in.

Next: audit safe boot trace storage regions and handoff ownership; hook known
stages in an isolated build, prove no corruption. For USB, first measure
framebuffer capture and implement bounded outbound transport with local
consent, disconnect handling and original UMS/HID preservation. Introduce
remote control only after authenticated pairing and explicit authorization.
