# Read-only EFI boot file protocol R27
Minimal SFS/OpenVolume plus root and one open fallback EFI file handle.
UTF-16LE fallback names only; no arbitrary paths, directory listing,
GetInfo, LFN or writes. Validate exact immutable FAT chain before open;
bounded short reads and seeking across fragmented clusters, checked
guest pointers, EOF and close. Serialized revision-1 guest tables.
Trusted caller reserves all objects and immutable backing, and must
register method traps. No guest CPU execution or full SFS compliance.
