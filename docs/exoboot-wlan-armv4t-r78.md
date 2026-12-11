# R78 - upstream WPA core ARMv4T portability

Parent ee0f245c. Compile 22 unmodified source modules from pinned
wpa_supplicant 2.11 with devkitARM GCC 16.1.0, -march=armv4t,
-mtune=arm7tdmi, freestanding, internal crypto, no stdout/WPA
message logging. A force-included header replaces only POSIX
includes and supplies little-endian byte-swap definitions.
No OpenSSL, OS socket headers, Linux driver or supplicant daemon
in this compilation. All objects use the same compiler ABI.
The relocatable core has ELF architecture v4T, 74869 text,
4 initialized data and 129 BSS bytes (75002 total, not Nyx delta).

Remaining symbols include libc/libgcc, memory allocation,
constant-time comparison, time and entropy, random pool and
event-loop timeouts. The full core is not executable yet.
No fake clock or entropy, key-installation callbacks or driver.
MD5 and RC4 legacy code is included for dependency accounting,
not an assertion of support for legacy Wi-Fi security modes.
No SAE or WPA3 core compiled in this target subset.

A separate minimal ARMv4T ELF links only reachable upstream
internal crypto and newlib routines using section GC; public
IEEE WPA2 PBKDF2 vector and SHA256 abc vector pass, as does
forced memory clearing. Executed under qemu-arm -cpu arm926
(ARMv5TE emulation, compiled ELF v4T). Linux exit syscall only
in test start assembly. Not a Nyx image or full handshake.
The first Windows GCC invocation from WSL could not locate cc1;
Clang probe was successful, but final all-GCC build used MSYS2
with devkitARM bin on PATH. No mixed compiler objects in final.

Reproduce:
  sh tools/check_wlan_armv4t.sh /path/to/wpa_supplicant-2.11.tar.gz /path/to/vector.elf
  qemu-arm -cpu arm926 /path/to/vector.elf
Requires arm-none-eabi GCC/newlib/binutils; output ELF optional.
The script checks source hash and architecture. No target hardware
contact, installation or production Nyx changes. CI host handshake
remains the earlier R77 configuration; this cross-build is local.
