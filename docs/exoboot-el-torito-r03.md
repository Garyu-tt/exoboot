# El Torito inspection R03 (#8)
Extract catalog LBA from ISO9660 boot record, validate catalog signature,
checksum, entry counts, no-emulation BIOS/EFI entry location and declared
load range. Supports a single catalog sector and ordinary section entries;
extension/selection criteria and multisector catalogs are unsupported.
EFI count 0/1 is retained, not treated as the full image length.
Output is metadata only: no executable loading or guest firmware.
Next: test actual media and validate embedded FAT image, EFI file paths and
PE/COFF architecture before connecting a virtual optical controller.
