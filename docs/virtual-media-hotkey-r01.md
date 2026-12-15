# Virtual media shortcut R01

Local Nyx physical HOME + Capture opens the existing Virtual Platform leaf
from the five-root shell. Both orders are supported; Capture alone takes a
screenshot on release. Holding the chord does not repeat; reconnect requires
neutral input. Modal/detail windows are not dismissed and the action is
deferred until outside input dispatch. This change performs no mount or
media attachment by itself. ISO/disk inventory retains its existing read-only
inspection callbacks. Virtual USB drives is explicitly disabled.

The desired runtime overlay is a separate provider contract: input capture,
display composition, guest-visible removable-device events, quiesce/flush
before eject and exclusive backing-file ownership. Skrillex needs a guest
controller implementation; native Linux/Horizon require OS cooperation.
A bootloader-only shortcut cannot intercept inputs after native handoff.
No claim of global runtime hotplug, no physical qualification.

Host test: cc -std=c11 -Wall -Wextra -Werror -pedantic tests/test_media_hotkey.c -o /tmp/test-media-hotkey && /tmp/test-media-hotkey

## Superseded entry point (#265)
The direct Virtual Platform shortcut is superseded by ZEPHYR native entry R01.
See [ZEPHYR native entry](zephyr-native-entry-r01.md) for the new menu.
