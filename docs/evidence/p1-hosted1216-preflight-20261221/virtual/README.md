# Installed replay with the Hoag wide-y selector

This CPU-only check compares two separately compiled parser fragments. It
copies and verifies the Skrillex replay sources, 42 quoted headers, the
Exoboot S36 profile source and the option decoder from the virtual presenter.
It retains the original replay argument checks and MMIO command construction.
Only the fixture suffix sends the resulting option string directly to
the original inline p1_hoag_options function.

Run in this directory on Linux or WSL with both source roots and a fresh
BUILD_TMP as described in the parent README.
Select one allowed CPU if CPU 0 is unavailable.

    nice -n 19 taskset -c 0 python3 -IB review_virtual_installed.py \
        --skrillex "$SKRILLEX_ROOT" --exoboot "$EXOBOOT_ROOT" \
        --scratch "$BUILD_TMP" > "$BUILD_TMP/current.json"
    cmp result.json "$BUILD_TMP/current.json"

The script uses GCC, Clang and static AArch64 GCC with QEMU user mode
on Cortex-A57. It checks the CPU affinity and niceness before compiling.
Temporary files are confined to a fresh directory under this directory
or the directory given by --scratch.

The 1280 reference uses the S36 candidate profile from
p1-stock-installed1280-candidate-20261220 with wide-y selected at index 24.
The 1216 case changes only indices 7 and 13, the decimal RAM amount and
the corresponding installed selector. Both have 1046 bytes including the
loader and NUL separators. Each uses the graphics budget, the same 128 MiB
COW cap, two input path strings and no network argument. The assembled
guest command must match the 404-byte command digest in the historical
p1-hoag-display-20261221/virtual/arguments.txt.

Each compiler rejects enabling both layout macros together. Per compiler
and layout there are two positive controls (wide-y with flip 1 and wide
with flip 0), 30 original parser refusals with exit 2, five candidate
policy mismatches with fixture exit 7 and five option decoder refusals
with fixture exit 8. In particular a 127 or 129 MiB COW cap passes the
general CLI and fails the candidate policy. The legacy 90-degree option
passes the general CLI and fails the virtual presenter decoder.

There is no image load, disk creation, memory allocation for a guest,
device access, launcher, firmware, live GPU or guest execution. Input
paths remain strings. The owner source is pinned for provenance only.
This test cannot validate the E820 layout, actual memory headroom,
compressed disk contents, runtime linkage or physical display.
