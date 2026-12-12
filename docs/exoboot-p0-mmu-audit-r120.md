# R120 - independent offline page table audit

Reuse the region plan validation from R119, but audit descriptor images
by walking every reachable entry rather than regenerating tables. Check
exact table and leaf descriptor fields, expected VA/PA and permissions,
unique table ownership, no cycles, no orphan used pages and exact leaf
count. Reject unexpected mappings anywhere in the lower VA tree.

Strict host GCC test PASS: 393216 single-bit descriptor mutations across
two fixtures and two permission snapshots all rejected; phase mismatch
and orphan pages rejected. Existing 1024 page walks and 8238 malformed
ELF inputs pass. Real R115 callable ELF included in regression.

Scope is offline validation, not physical memory readback, proof of
external alias absence or hardware MMU qualification. No register writes,
cache or TLB changes, execution or deployment. Hosted CI not checked.
