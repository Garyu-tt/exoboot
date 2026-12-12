# R79 - full upstream WPA2 state machines on ARMv4T QEMU

Parent 04088376. Extend the pinned upstream 2.11 ARMv4T
build with the authenticator, its IE/PMKSA code and AES wrap.
The original state machines and internal crypto are unmodified.
The optional laboratory ELF includes only test OS services:
bounded 256 KiB newlib heap, 64 timer slots, virtual time,
Linux ARM getrandom and exit syscalls. No real interface,
radio, DMA or captured traffic. CONFIG_NO_RANDOM_POOL is
used only for this laboratory, with Linux getrandom as the
provider. It is not a selection or qualification of target
entropy. Test-only AP header compatibility is explicitly gated.

Reuse R77 synthetic EAPOL queue and public example credentials.
Verify full successful four-message WPA2 handshake, matching PTK,
simulated PTK/GTK installation, rejection of wrong PMK and
damaged message 3. Add dropped first message scenario: dispatch
the upstream retry timeout at its virtual deadline, then complete
the exchange with matching keys. Test destroys timers and asserts
all pending timers retired. No general-purpose event loop or
production allocator; timer execution is driven by the test.
Network-session transition to ADDRESSING remains test-only.

Reproduce (devkitARM GCC/newlib/binutils):
  sh tools/check_wlan_armv4t.sh archive.tar.gz vector.elf lab.elf
  qemu-arm -cpu arm926 vector.elf
  qemu-arm -cpu arm926 lab.elf
ELFs tagged ARMv4T; QEMU CPU is ARMv5TE. Three public vector
checks and four handshake scenarios repeated five times PASS.
Native R77 three handshake cases PASS; MEAPI 234 passed, six
skipped. Initial QEMU fault due to newlib's _sbrk_r provider
resolved with bounded test implementation. No Nyx build or
installation; no production integration, BDK allocator,
physical entropy, hardware transport or key installation.
WPA3 target port remains separate. No cross-build CI run.
