# Strict USBIP acceptance publisher: independent controls

Reviewed exact source SHA256:
`3195dfa20b4b4018cc7d25702f9f6bc211de267c546399edcc4d4a486735bb67`.
The source snapshot is `accept_usbipd_transport_reviewed.py`; production is
`tools/p1/accept_usbipd_transport.py`. The review did not edit the production
helper or touch USB, COM, WSL or network configuration.

`acceptance_controls.py` runs actual publisher functions on temporary files.
All 25 cases in `acceptance-control-result.json` pass. The positive case
checks a CRLF console response, exact expected boot/nonce, complete network
digest, frozen serial bytes and acceptance/retain hash chain. Negative cases
cover wrong guard state/nonce; disconnected, stale, future or wrong-device
capture; command echo alone; wrong response nonce/boot; same-length corrupted
and truncated data; malformed/missing files; and existing receipt preservation.

Injected `fsync` and hard-link failures at each of the three publication
stages leave `retain.json` absent. A destination created concurrently is not
overwritten. A partial saved `serial-proof.bin` or complete `acceptance.json`
does not authorize retention while the final retain request is absent.

The commit point is successful creation of `retain.json` by `os.link`.
After that point its receipt is complete and verified; a subsequent failure
removing the `.pending` link could report a publisher error despite a committed
request. Read the guard's actual final status to determine retained versus
restored state. The independent controls do not claim every possible OS or
filesystem error can be rolled back after this commit point.

Windows active-file sharing and the USB transport itself were not simulated
by these controls. Physical attempt03 supplies separate actual evidence that
the publisher read the active capture and the guard accepted the resulting
proof. The previous zero-byte attempt02 acceptance remains unchanged.
