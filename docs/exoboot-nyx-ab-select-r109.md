# R109 - exercise the actual IPL A/B selector

Extract the IPL slot selection policy into a shared callback-based
function used by bootloader/main.c and the host test. The physical IPL
still uses its existing SHA-256 image reader and FAT compare-and-commit.
No new boot mode, journal format, watchdog operation or device command.

Test both slot directions: two unconfirmed boots consume attempts,
third boot rolls back, successful confirmation persists, bad candidate
retains good, bad confirmed image refuses trial, ambiguous metadata
refuses selection. Failed commit returns the verified good image
without a second write, whether the failed acknowledgement hid a
persisted record or not. Handoff cleared on non-trial return.

Native IPL build PASS, 111040 bytes, SHA256
bddac0d476b4fe217052571f14a657e8d16513839d0f84874da0f95973fdbd1f.
Nyx unchanged from R108, 599653 bytes. Host selector regression PASS.
This is actual shared code under mocked storage, not hardware reset or
physical FAT power-cut qualification. Previous R107 deployment block
not retried. No firmware deployment, watchdog arming or PMIC writes.
Safe profile and hosted CI unverified.
