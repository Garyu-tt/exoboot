# EFI table serialization R22 (#8)
Serialize 64-bit EFI_SYSTEM_TABLE and EFI_BOOT_SERVICES at explicit
little-endian offsets, with table signatures, revision 2.00, sizes,
reserved fields and standard CRC32. Caller supplies guest addresses of
the firmware vendor string, runtime services, boot services, optional
console/configuration tables and every service entrypoint (reserved
slot zero). No host pointer is embedded. Tables are byte buffers, not
mapped firmware or callable implementations. Revision 2.00 is only a
layout selection, not a compliance claim. Runtime services, calling
convention, guest mapping, service dispatch and exit-time table updates
remain future work. Tests verify serialized offsets and CRC.
