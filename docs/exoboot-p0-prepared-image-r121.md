# R121 - unified offline image preparation

Compose the ELF reader, compact backing layout, initial page table
builder and independent table audit into one preparation operation.
Validate all capacity and table constraints before writing the compact
buffer. Copy the two file-backed segments to their backing offsets;
zero all remaining used bytes, including workspace and stack, without
writing unused buffer capacity. Guard and virtual gaps consume no
backing. Source, destination and output object must be disjoint.
Return value is authoritative; invalid/overlapping arguments are
rejected before modifying any object. After valid disjoint arguments,
ready is cleared until successful completion.

Local strict GCC tests PASS on synthetic and real R115 ELF. Compact
backing 28672 and 73728 bytes respectively, plus three used table pages.
Byte-for-byte verification including unused buffer canaries and four
refusals per fixture. Existing 393216 descriptor mutations, 1024 page
walks and 8238 malformed ELF cases PASS. CI paths updated.

This is an ordinary host buffer and an initial RW/NX table snapshot.
No physical allocation, MMU activation, cache or TLB operation, guest
execution or firmware deployment. Prior blocked installation not
retried. Hosted CI not checked.
