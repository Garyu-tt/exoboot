# R126 - platform-neutral fixed witness runner lifecycle

Accepted R125 ARM64 run 49011175522, job 150750578358, all steps success.
Extract the existing fixed-witness Linux runner lifecycle into a small
portable contract: prepare, publish, invoke, retire, clear. Bind a copy
of callbacks per synchronous attempt. Any uncertain result quarantines
the runner; no retry or automatic resource release. Known completion
with refusal still retires and clears the code. Linux test uses the
contract with existing mmap/mprotect adapter and exits the child on
uncertainty. No concurrent use or interrupt safety is claimed.

Local strict GCC lifecycle matrix: 24 cases plus invalid size and busy
refusal PASS. Integrated host syntax compile PASS. ARM64 CI pending.
This contract does not implement hardware memory ownership, barriers,
MMU register setup, physical invocation or recovery. No firmware
changes/deployment or retry of blocked installation.
