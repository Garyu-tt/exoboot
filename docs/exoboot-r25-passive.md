# R25 - scheduler-neutral passive EXR

The passive engine has separate enumeration, RX submission/completion,
TX submission/completion and teardown phases. Idle polls do not resubmit
DMA or seize local input. Only PING, STATUS and EXIT are accepted. Existing
manual EXR retains its original command set and local consent.

EDCI and XDCI adapters now have single bulk completion inspection APIs.
The BDK adapter acquires the existing exclusive gadget owner, uses the R24
enumeration API, and releases ownership after controller shutdown. No
scheduler calls the adapter yet; the unused functions may be removed by
linker garbage collection. Actual EP0 latency and teardown correctness
require hardware measurements. Do not enable it at boot until USB ownership
handoff, reconnect, and local recovery are validated.

The existing local EXODUS-tumor-board-probe-r01/cpu_mbox.h demonstrates
BPMP/CCPLEX shared-memory mailbox, heartbeat and failure breadcrumbs. Its
README identifies the BPMP as ARM7 and the CPU0 stub as Cortex-A57. Reuse
the IPC design, not the diagnostic payload or fixed memory addresses.
This is not evidence of a FreeBSD BPMP port. R24 localization backlog retained.

Host tests exercise 1000 idle enumeration polls, 1000 idle RX polls and
1000 pending TX polls, deny all nine privileged/non-discovery opcodes,
check status, short reads, stop retry and cancellation. Firmware compiles.
No automatic service, cross-OS residency or physical USB test in R25.
Nyx 497205 bytes, SHA256
b1005c030963be65296439d2bf43462e63a13a907edb3835a8fa7f00b9d674be.
