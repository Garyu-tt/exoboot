# RAW image creation R11 (#10)
Explicit create-new service for zero-filled RAW/IMG images in exoboot/disks.
Uses real FatFs declarations, caller-owned aligned buffer and optional
progress/cancel callback. No overwrite, auto-delete, resize or conversion.
Size is sector aligned, bounded to 4 GiB minus 512 bytes for FAT32.
Sequential zero writes (not merely seek/allocate uninitialized clusters)
prevent stale storage bytes from becoming visible to a guest.
Errors/cancellation after creation can leave partial images; no automatic
cleanup. Verify free space and confirm in the eventual UI before calling.
Mock tests exercise existing file rejection, short write, cancellation,
sync and close failures. No physical SD or UI creation action yet.
