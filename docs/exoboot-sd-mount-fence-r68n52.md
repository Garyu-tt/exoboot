# R68n52 - Nyx SD mount identity fence

Parent 183e4130. Nyx-only FatFs registration notification
starts a pending identity fence for DRIVE_SD; first successful
disk status or operation pins the current cached identity.
Mismatch or unavailable identity after pinning latches FAULT.
Automatic disk_initialize cannot repin. Explicit f_mount
registration or unregistration changes the fence lifetime;
guarded retirement notifies only after successful sync.
Other drive registrations do not affect SD. Bootloader config
does not enable the hook. Existing raw driver paths unchanged.

This is not all-path exclusive ownership. Driver-internal retries
can already have performed I/O before a post-check detects a
changed epoch. Explicit legacy registration can reset the fence
and invalidate handles; caller is responsible for proper retirement.
The sd_mount already-mounted fast path can still report success
while subsequent filesystem operations fail. Cached CID and
sampled presence do not prove physical identity or DMA retirement.
No change to USB runtime, write policy or update paths.

182 actual Nyx diskio scenarios per native x86-64, AArch64/QEMU
and ASan/UBSan with synthetic driver callbacks. Four added cases
cover loss during read/write/sync, persistence of the fault across
reinitialization and explicit registration lifecycle. Real FatFs
RAM-disk fixture: 40 normal cases and four separate identity-loss
scenarios per platform; registration hook counts notifications
there, while the existing fixture arbiter enforces identity.
Visual 27, routes 34, MEAPI 240 (234 pass, six skipped).
Nyx ARMv4T build 569989 bytes SHA-256
f03baffd9014b90c005310b846d24ac9277c81205c867398843c1af6d82c03c4.
Existing unused helper, indentation and RWX warnings remain.
No physical SD test, console contact or installation.
Next: audit mount fast path and explicit retirement before
qualifying ownership; WLAN save remains disabled.
