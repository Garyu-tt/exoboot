# R118 - linked virtual layout and compact backing plan

Compose the R117 ELF parser and V2 call-storage requirements into one
pure layout planner. Preserve linked segment virtual addresses, append
separate generated-code capacity, writable call storage and guarded
stack. Pack backing ranges independently, skipping virtual gaps and
guard pages. Initial/final permissions are declarative only: RW to RX
for code, RW to R for rodata, RW for data and stack. No RWX region.
Caller supplies already-owned windows and independently justified context
and stack sizes. This does not install mappings, establish ownership,
allocate physical memory or prove absence of external writable aliases.

Local GCC strict host tests PASS, including 8238 malformed ELF cases,
4 range/overlap cases, actual R115 image staging and layout for 4/16/64
KiB granules. With 128-byte context and 8192-byte stack, backing sizes
are 73728, 114688 and 327680 bytes respectively, excluding page tables.
Short virtual or backing capacity refused without changing output.
Callable CI includes the new checks; hosted execution not verified.
No firmware build, physical mapping, deployment or guest execution.
Previous blocked installation not retried.
