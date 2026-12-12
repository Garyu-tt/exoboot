# R101 - IPL version and A/B migration readback

Offline SD inspection after R99 boot attempt: journal sequence 1,
confirmed A, trial B, two attempts remaining; second record absent.
Both slot hashes match. No recorded trial, not a proven rollback.
The old Exoboot IPL uses a strictly newer version for its private
update channel. Both previous payload and update file had 655/0.
Increment IPL release byte to 1, retain upstream 6.5.5 version and
Nyx ABI. Native build PASS; compressed and uncompressed IPL headers
both have ICTC655/1. Compressed size 110352 bytes (within 126296).

On owner-provided SD, backed up both previous IPL files on PC and SD,
verified hashes, then installed the new image as payload.bin and
bootloader/exoboot-update.bin. SHA256 readback for both:
0d65833b2afd4357e7b21bbb531ba89595a2c531a5c155cd01f02d58c83fe241.
Stock bootloader/update.bin unchanged; both Nyx slots and journal
unchanged and reverified. No NAND or modchip writes. Physical boot
of revised IPL and slot B confirmation not yet tested.
