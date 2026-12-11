# R68n17 - local IPMI settings draft

Baseline 25b124f1. Remote Management now opens an IPMI Settings
detail page, reusing the existing layout, controller-selectable
LVGL buttons and R68n16 keyboard. Hostname, public administrator
username and HTTPS port are editable with explicit Save draft.
Closing without saving discards pending edits. mDNS draft toggle
updates volatile settings immediately. Defaults: exoboot, empty
username, 443, mDNS off. Hostnames are single DNS labels, normalized
to lowercase; username syntax is a local proposal, not an account
backend contract. Port 1..65535. Values remain in RAM only; no
service, DNS registration, account, credential or file is created.
The UI explicitly marks DHCP/static configuration and password/TLS
as unavailable. Password preview still retains only a character count.
Do not enter real credentials into any preview/public input.

Validation: 100768 enumerated character and port cases per x86-64,
AArch64/QEMU and ASan/UBSan run, plus hostname/username boundaries
and atomic invalid commit checks. 20 visual/source tests, 34 route
tests, 239 MEAPI tests (233 passed, six skipped). Existing detail
lifecycle harness and guest-memory CI extended.
Nyx devkitARM build: 548077 bytes (+4424 vs R68n16).
SHA256 68e420d5fdedc60caa3328229e6cff13e1a57e28252fb37ff1b3191fe6fa54a3.
Existing unused helper and RWX linker warnings remain.

No physical rendering or controller acceptance, no actual IPMI
or HTTPS server, authentication, remote access changes, console
contact or firmware activation. Next: IPv4 draft validation and
persistence of nonsecret settings; protected credential handling
requires separately qualified local input/capture isolation.
