# Virtual media shortcut R01

> **SUPERSEDED by ZEPHYR R07:** This Nyx shortcut prototype is historical and
> is not linked in current firmware. ZEPHYR is runtime-only; see
> [ZEPHYR runtime R07](zephyr-runtime-r07.md).

The R01 prototype made local Nyx physical HOME + Capture open the existing
Virtual Platform leaf from the five-root shell. Both orders were supported;
Capture alone took a screenshot on release. Holding the chord did not repeat;
reconnect required neutral input. Modal/detail windows were not dismissed and
the action was deferred until outside input dispatch. The shortcut performed
no mount or media attachment by itself. ISO/disk inventory retained its
existing read-only inspection callbacks. Virtual USB drives remained disabled.

The desired runtime overlay is a separate provider contract: input capture,
display composition, guest-visible removable-device events, quiesce/flush
before eject and exclusive backing-file ownership. Skrillex needs a guest
controller implementation; native Linux/Horizon require OS cooperation.
A bootloader-only shortcut cannot intercept inputs after native handoff.
No claim of global runtime hotplug, no physical qualification.

Host test: cc -std=c11 -Wall -Wextra -Werror -pedantic tests/test_media_hotkey.c -o /tmp/test-media-hotkey && /tmp/test-media-hotkey

## Superseded entry point (#265)
The direct Virtual Platform shortcut was superseded by the historical ZEPHYR
native entry R01. That Nyx entry was later superseded by runtime-only R07 and
is not a current firmware menu. See the
[historical ZEPHYR native entry](zephyr-native-entry-r01.md).
