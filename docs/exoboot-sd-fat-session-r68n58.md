# R68n58 - cooperative protected SD session API

Parent e6b548e3. Add exact volume occupancy query and opt-in
Nyx sd_fat_begin/current/end API. Refuse adopting any existing
drive-0 registration. Fresh mount and guard acquisition precede
issuance of a monotonic 64-bit generation token. Reject stale
tokens, duplicate acquisition and legacy sd_mount/unmount/end
or checked retirement during a session. Open handles prevent
retirement without fault; failed identity or retirement latches
session FAULT with no automatic recovery. Keep write policy
and existing USB/update behavior unchanged.

19 integrated sd.c/diskio/FatFs RAM-disk cases per x86-64,
AArch64/QEMU and ASan/UBSan; five new scenarios cover occupied
volume, duplicate begin and stale token, open handles, clean
reacquisition and sync failure quarantine. FatFs 47 distinct
scenarios, diskio 182, admission 97, management 16, visual 27,
routes 34, MEAPI 240 (234 pass, six skipped). Existing CI
runs the extended mount suite.

Nyx ARMv4T build 572149 bytes SHA-256
9d690c527e927da95e6250dfa76875548ee24cb8965f947964b627900b741183.
Existing unused helper, indentation and RWX warnings remain.
No production client invokes the new transaction API yet; linker
may discard unused entries. Trusted serialized caller must exclude
other FAT users and establish prior I/O retirement. Direct FatFs
or controller APIs are not a security boundary, and the token
does not prove DMA retirement or durable flash writes. No physical
SD operations, target contact or installation. WLAN save disabled.
Next: exercise the WLAN draft transaction using this API on
the synthetic integration fixture.
