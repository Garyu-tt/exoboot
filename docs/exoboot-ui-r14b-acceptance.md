# Obsidian R14b - physical nested page acceptance

R14a hardware captures showed two empty rows in Connectivity due to
legacy two-column indexing. Compact Connectivity and Virtual Platform
to consecutive slots 0..3, preserving callbacks and disabled states.
New source regression checks both pages. USB Device Services opened
on R14a, Down revealed all remaining devices through USB Gamepad,
and virtual gamepad B returned to Connectivity. Read-only access
policy was visible. No USB export or storage operation initiated.

34 route, 17 visual/lifecycle and 6 MEAPI checks pass. ARM Nyx
538861 bytes (unchanged size), SHA256
c1f6eb0f06556e26ca91c29b9c5b53b9c791c5520fdd9fd02d3b97d71190a102.
Authenticated stage, preflight slot 03, activation and reload PASS.
Info returned after reload. Physical screenshots of both corrected
pages confirm consecutive rows and disabled runtime/guest execution.
Local capture artifacts in build/r14b-*.ppm, not committed.
Existing unused-function and RWX warnings remain. Physical Joy-Con
input, all nested dialogs, cold boot and live operations are not
fully qualified. No NAND or partition writes; only native Nyx
firmware update on SD.
