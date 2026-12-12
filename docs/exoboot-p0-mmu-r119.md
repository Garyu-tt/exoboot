# R119 - offline AArch64 page table image

Build independent initial and final stage-1 EL1 descriptor snapshots
from the R118 image layout. Fixed diagnostic profile: 4 KiB granule,
39-bit lower VA, at most 40-bit PA, EL1-only mappings, AttrIndx 0
(requires separately configured normal-memory MAIR), inner shareable.
Initial pages RW and execute-never; final code RX, rodata R, data RW.
Final generated-code permission describes a post-generation snapshot,
not a live permission transition. Guard and gaps remain invalid.
Reject backing aliases within the plan, overlap with table pool,
invalid permissions, ranges and insufficient table capacity.
Failed output has used=0; discard all descriptor bytes.

Host GCC strict test PASS: 1024 page-walk observations across two
fixtures and two snapshots; six invalid plans per fixture refused.
The real R115 image requires three 4 KiB table pages, plus 72 KiB
backing under the synthetic context and stack assumptions. Existing
8238 malformed ELF cases and four range/overlap cases PASS.

No physical allocator, live translation regime, MAIR/TCR/TTBR/SCTLR
configuration, cache/TLB maintenance or break-before-make implemented.
No proof against external aliases or physical memory ownership.
No hardware execution, firmware deployment or retry of blocked install.
Hosted CI not verified. 16/64 KiB remain layout-only profiles.
