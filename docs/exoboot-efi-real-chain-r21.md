# Real EFI media chain R21 (#8)
Generate a minimal x64 EFI application with the MinGW toolchain, format
FAT12/16/32 with dosfstools, copy the fallback boot filename with mtools,
and wrap FAT12 in an El Torito EFI ISO with xorriso. The regression
extracts bytes through the actual Exoboot FAT/ISO APIs, compares to the
independent file, validates PE metadata and stages the image at its
preferred base. The sample is synthetic, not an OS installer. No guest
CPU execution, UEFI service calls or Secure Boot verification.
