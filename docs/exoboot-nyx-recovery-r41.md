# R41 - read-only loader fallback

The Exoboot IPL first opens its normal frontend; if missing, unreadable, outside 160 bytes..16 MiB, or invalid magic/version, it scans numbered Exoboot backups from 99 to 00. Exact read length and close status are checked. It never selects staged candidates or stock Nyx, and never modifies files during fallback. Highest slot is preferred, not necessarily newest by date. If no usable image is found the existing recovery console remains available.

This is structural validation, not complete integrity verification: legacy images lack persistent expected hashes. It does not detect valid-header corruption or crashes after entry, and does not restore the active path. A boot-success handshake and persistent hashes remain future work.

Validation: five selection scenarios and five direct validation assertions; 20 route tests, 13 Python MEAPI tests; full devkitARM build. Initial link failure from unavailable s_printf resolved using fixed path template; source-route regression resolved by retaining the existing literal active path. Existing linker RWX and nested make warnings remain. Payload 107826 bytes (uncompressed 132281); Nyx unchanged 518989 bytes.
Payload SHA256: 2f011d71e0a44dea82136581cc216151e5eb90b9dea9499b98f77474ead48210.
No physical Switch test or installation. Requires new IPL payload, not just a Nyx update. Previous host artifacts preserved.
