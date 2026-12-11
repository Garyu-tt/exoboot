# R45 - MEAPI live snapshot viewer

Owner uses Native; Safe development is deferred, and no storage feature changes are included.
Host viewer tools/exoboot/meapi_kvm.py uses Tk and one exclusive USB owner, authenticated pointer clicks interleaved with screenshot chunks, and a bounded latest-frame queue. R37 uses raw captures; R38+ requests LZ4. No automatic replay after an ambiguous command or link error. No power controls or gamepad UI in this first viewer. Frames are sequential snapshots, not a high-rate video codec or delta transport. No guaranteed frame rate.

Fixed the firmware dispatcher upper bound from 0x208 to MA_GAMEPAD (0x209); previous gamepad implementation was unreachable. Tests cover dispatch and denial of the next unknown opcode, 200 link sessions, and four host KVM tests including interleaving and no replay. 19 Python MEAPI tests and 20 route tests passed; full ARM build passed with existing warnings. No hardware deployment or viewer acceptance was performed. R37 activation problem remains unresolved; R45 needs hardware qualification before deployment.
