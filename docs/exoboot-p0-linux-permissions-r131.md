# R131 - integrate audited target VA with Linux VMA observations

R130 ARM64 callable run 49012953696 completed successfully.
Build and audit both ready/executing snapshots before the mapped test.
Bind the generated-page transition to the exact VA in each delta.
Linux changes process permissions through PROT_NONE, with /proc/self/maps
readback before, between and after transitions. Verify RX before
invocation, RW/NX before clearing and zero bytes after return. Refuse
wrong initial permissions and RWX requests. Kernel handles TLB changes.

This checks Linux VMA metadata, not hardware PTE values. PROT_NONE is
not an unmap; no R130 physical-descriptor receipts are fabricated.
No firmware deployment, physical Switch launch or retry of blocked
installation. Linux integration requires hosted ARM64 CI.
