# EXR USB descriptor prototype R07 (#11)
Portable USB 2.0 vendor-specific descriptor builder with separate full/high
speed configurations, qualifier and two EP1 bulk endpoints. No strings,
BOS, Microsoft OS descriptors or SuperSpeed claim. Requires supplied
authorized VID/PID; synthetic identifiers appear only in host tests.
OUT is reserved for future protocol and must not accept control commands.
The builder is not connected to hardware. Next: choose authorized IDs,
bind descriptors to EDCI/XDCI safely, handle null optional descriptors and
class requests, configure endpoint state and bounded cancellation, then
test a single outbound snapshot on actual hardware. Do not modify UMS/HID
identity or claim compliance based on descriptor tests alone.
