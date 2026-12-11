# R68n20 - read-only startup IPMI configuration

Baseline 4ad6f289. Load IMP1 public settings once during Nyx
resource initialization while SD is already mounted. No extra
mount, no automatic save, backup promotion, staging recovery,
account creation, credential handling or network activation.
Use valid primary; fall back to backup only when primary is
absent. Invalid record or I/O error uses safe default settings
(exoboot, empty username, DHCP, 443, mDNS off).
Startup source shown separately in Remote Management.
View current draft shows all public RAM settings and IPv4
validation status, not live link or server state.

17 additional startup cases: nine primary/backup combinations,
seven read-operation failures, and unavailable mount. Verify
safe defaults and unchanged mock file entries. Total 1189 counted
storage cases on x86-64, AArch64/QEMU and ASan/UBSan; existing
config commit fault matrix passes. 23 visual/source and 34 route
tests pass; 239 MEAPI tests (233 pass, six skipped).
Nyx devkitARM build: 559141 bytes (+2600).
SHA256 b882cd979c6b16357042dc75266542d5698169c36b5e0c930e4066d98a6c1391.
Unused helper warnings and RWX linker warning remain.
No real SD boot/read, rendering or controller acceptance, console
contact, installation or activation. Next: qualify local protected
input and secret storage separately before enabling credential entry.
