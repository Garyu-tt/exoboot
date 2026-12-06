# Skrillex EFI execution integration R35
Use the exact AMD64 local source closure granted GPL-2.0-or-later in
Skrillex #383, pinned to e3ea75b41d699456a0a258ada86df49a80cfcb47.
The host regression links that closure with Exoboot and boots the same
trusted PE fixture as the independent Unicorn test. System mode uses
prepared identity paging and one-instruction budgets. EFI traps are
handled before CPU fetch with the existing context router. CI verifies
the local source list and SPDX closure, then tests reference and native
AArch64 under QEMU user mode. No source vendoring. This is not a
production sandbox: RAM is RWX, page tables are prepared externally,
and no arbitrary/untrusted image is supported. No Switch firmware
linkage, physical launch, operating system boot or final target license
clearance. CI must pass before execution can be claimed.
