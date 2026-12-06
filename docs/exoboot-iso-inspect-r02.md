# ISO inspection R02 (#8, #10)
Read-only ISO9660 primary descriptor inspection through the block API.
Reports volume identifier, declared volume size and presence of an El Torito
boot record identifier. A boot record is NOT proof of bootability, UEFI
compatibility or valid boot catalog. No filesystem mounting, execution or
device mutation. Deliberately bounded to 64 descriptors, 2048-byte geometry.
Next: validate actual boot catalogs, EFI platform entries, image boundaries
and virtual optical device integration. Test with original installer media.
