# Virtual USB device R08

Isolated high-speed USB2 mass-storage device model reuses the existing
descriptor builder (caller-selected VID/PID), setting interface class
08/06/50, and binds two bulk endpoints to the R04 BOT core. Implements
a subset of standard control requests, delayed SET_ADDRESS status commit,
configuration, GET_MAX_LUN, class reset and endpoint halt operations.
Host regression exercises descriptor reads, address status success/failure,
configuration, two-LUN reporting, read from a synthetic disk through
CBW/data/CSW, invalid CBW and class recovery.

This synchronous model expects complete transfers and does not implement
USB packet assembly, every control request, full BOT error matrix,
xHCI transfer rings or guest runtime integration. It is not a registered
USB device and no guest OS enumeration is claimed. No hardware writes,
no HOS support. Production USB identifiers must be authorized by provider.
