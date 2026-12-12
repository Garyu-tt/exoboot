# R116 - A57 witness memory requirements

Using the pinned Skrillex V2 source from R115
9aa56e0427fbdef5d385c342381c569afa168abf, devkitA64 GCC 16.1.0
measured workspace 4656 bytes aligned 16, receipt 24 bytes aligned 8,
and staging 1024 bytes. Compile-time AArch64 ABI assertions verify
these against the actual independent header; added to callable CI.

Offline geometry reserves separate native/translator code, rodata,
generated code capacity, writable call workspace/receipt/context,
guard page and stack. Generated capacity is separate from workspace
staging. The model computes sizes, not mappings or ET_EXEC relocation.
Context size and stack bounds remain caller-qualified inputs. No board
address chosen, no MMU permissions installed, no physical allocation.

3861 geometry cases and three edge refusals PASS; prior reservation
74896 cases and 12 edge cases PASS. Local AArch64 ABI compile PASS.
No firmware rebuild required for host-only additions. No deployment,
no execution, no retry of blocked operation. Hosted CI not checked.
