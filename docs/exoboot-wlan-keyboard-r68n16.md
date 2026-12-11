# R68n16 - keyboard preview and local management roadmap

Baseline 405b5b0f. Connectivity gains Wi-Fi Keyboard Preview.
Uses the existing LVGL button widgets and detail lifecycle, not
the disabled lv_kb widget: controller spatial navigation currently
selects individual lv_btn objects. Three pages cover printable
ASCII, with case, symbols, space, backspace and clear. Preview
stores only length, discards all key characters, and explicitly
warns not to enter a real password. No association or secret
storage. Closing the detail view resets the state and pointers.
Actual protected credential input remains gated on local-only
input/capture isolation and the qualified credential consumer.

See exoboot-local-network-ipmi-plan.md for operator requirements,
local WLAN settings and IPMI-like browser management configuration.
No live management service or credential setup enabled.

Host: 120 key positions, 95 printable ASCII values; bounds and
mask checks. AArch64/QEMU and ASan/UBSan pass. 19 source visual and
34 route tests pass, including existing detail cleanup regression.
Initial extracted GUI lifecycle mock needed the new header and
string include; fixed test harness, reran successfully.
Nyx devkitARM incremental build: 543653 bytes, SHA256
173e5f7f4aa89744fefdac93d5aeab80c18af9f226c60af4d18124e42ab9bd21.
Existing unused helper and RWX linker warnings remain.
No real rendering or controller test, no console contact, no
firmware installation or activation. MMIO/PCI work deferred
to prioritize the newly requested local setup.
