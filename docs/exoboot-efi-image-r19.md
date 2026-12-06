# Embedded EFI image R19 (#8)
A read-only 512-byte block view of a selected El Torito EFI no-emulation
boot image, with 2048-byte ISO bounce reads. Revalidates catalog and BPB,
bounds image extent by ISO volume and explicit sector count (except 0/1),
checks basic FAT geometry and table capacity. Does not prove the FAT
filesystem is valid, mount it, find EFI executables or execute firmware.
Rejects non-512-byte FAT sectors and unsupported geometry. Caller owns
immutable ISO and aligned scratch. Synthetic host fixtures only.
