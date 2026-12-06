# Guest RAM mapping R13 (#9)
Checked physical RAM range access for future virtual controllers.
Sorted nonoverlapping regions, explicit read/write permissions, overflow
and gap rejection. Complete range preflight before copying, including
cross-region spans. Caller owns stable mappings, disjoint host backing
and nonaliasing bounce buffers. Not a guest MMU, IOMMU, actual DMA or
Skrillex integration. No host pointer is derived from a guest address.
Host tests cover cross-region copies and failure before mutation.
