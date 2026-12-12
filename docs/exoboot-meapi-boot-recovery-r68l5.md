# R68l5 - recover boot after R68l4 logo hang

Physical report: R68l4 (529105 bytes) hung at the logo with the
existing c054e24 IPL. SD readback matched the installed SHA256.
Restored the previously hardware-accepted R37 (509637 bytes,
d10ab46cbb1c45955850d252e0b87a911c4176f4a537489a2da59ff96d28f65c)
from numbered backup, preserved the failed image separately.

Root-cause candidate with a confirmed software defect: the custom
BDK s_printf/s_vprintf did not consume unsigned decimal %u arguments.
The eagerly constructed Management tab used %u followed by %s, so
the SoC integer could be dereferenced as a string pointer. Other GUI
paths used mixed formats too. A test of %02u failed before the patch.
Added real unsigned conversion to both formatters, preserving signed
decimal and hexadecimal behavior and avoiding signed INT_MIN overflow.

Removed optional PCIe/PLLE hardware sampling from GUI construction.
The existing authenticated, explicit MEAPI evidence callback remains
available after display initialization and USB provisioning. No new
hardware writes or arbitrary register access. The boot route test now
guards against eager sampling in Management.

Host and AArch64/QEMU formatter tests pass, including zero, UINT_MAX,
INT_MIN, mixed string/number arguments and padding. Route checks:
26/26; Python admin: 6/6. ARM Nyx build: 526361 bytes; SHA256
247924b4948083f17b9fac0f25c19f1d6a617e3b3723b22531969434459fd361.
Existing compiler and linker warnings remain. Physical confirmation
of this root-cause hypothesis requires a new boot test. The IPL,
stock Nyx, Safe profile, provisioning and user partitions are unchanged.
