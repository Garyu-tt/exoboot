# Virtual disk partition inspection R09 (#10)
Generic read-only block device inspection for primary MBR entries and
primary GPT (512-byte sectors, 128-byte entry size, max 4096 slots).
Checks header/entry-array CRC32 and partition range bounds; counts
nonempty primary entries. Rejects hybrid MBR, unsupported GPT geometry
and malformed structures. Does not follow extended partitions, compare
backup GPT, detect partition overlaps or inspect filesystems.
Independent of image format: use with RAW, segmented or compatible
QCOW2 backend after attachment. Not yet wired into Nyx.
