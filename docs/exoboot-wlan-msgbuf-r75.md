# R75 - MSGBUF immutable completion replay

Parent fab59271. Adapt completion layouts from pinned
Windows-for-Switch-Drivers a9b8428ed5c01a022bb615a3201ac99e8c9b8f42
bcm.c SwWifiMsg, SwWifiRxComplete and SwWifiTxStatus.
The replay subset handles ioctl response, WLAN event, TX status
and RX completion items, with exact item size, bounded payload
and captured slot ownership. Consume each expected (kind,id)
at most once per capture generation. Unexpected or malformed
completion faults the replay; no automatic repost or recovery.
Ring walk validates modulo indices, exact normalized capture
size and optional per-item prefix; cursor advances only over
successfully consumed records. The normalized prefix convention
is not an assertion about actual hardware ring stride.
This is a bounded offline replay, not a runtime allocator or
live MSGBUF driver. Caller supplies immutable snapshots and
independent generation/ownership evidence. No MMIO, DMA,
hardware index writes, firmware commands or real buffer posts.

Extend existing backend integration fixture to route synthetic
MSGBUF event and RX completions through the R74 event decoder
and R70 DHCP transport. Verify complete scan, association
observation, DHCP, ARP, VirtIO and loss lifecycle. No changes
to association authentication requirements. CI sanitizer
coverage extended.

11640 replay cases and 111 backend cases on each native x86-64,
AArch64/QEMU and ASan/UBSan (35253 runs). Replay tests include
all message types for each ring, lengths, truncation, offsets,
wrap, duplicate retirement, stale generation, short backing
buffer and partially consumed ring. Backend synthetic traffic
56 outgoing frames per run. No live capture or hardware test.
No production caller; Nyx not rebuilt. No device contact or
firmware installation. Physical PCIe/UPHY, real MSGBUF transport,
DMA ownership and WPA supplicant remain unqualified.
