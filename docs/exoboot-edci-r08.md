# EXR EDCI enumeration R08 (#11)
Experimental dedicated entry point usb_device_enumerate_exr(vid,pid,local_consent).
Requires initialized, exclusively owned EDCI controller and authorized USB
identifiers. No default identity, no UI caller, no boot-time activation.
Generic gadget enumeration still rejects EXR; XDCI remains unsupported.
Builds separate typed descriptors from R07, with bulk rather than HID
routing. An EXR-only standard EP0 request allowlist rejects class/vendor
requests, absent optional descriptors, invalid settings and oversized
requests before reaching legacy request handling. Existing UMS/HID requests
are unchanged. The caller must tear down after any success/failure.

Tests validate request shapes using the real BDK header; firmware build
checks integration. Hardware enumeration, reset/disconnect and data
transfer are NOT validated. Before enabling a UI entry, resolve legitimate
VID/PID, verify controller ownership, bounded abort and teardown, and
perform target tests. XDCI requires separate speed/state validation.
