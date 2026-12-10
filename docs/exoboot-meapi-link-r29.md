# R29 - MEAPI multiplexed USB pilot

EMX1 now has a compiled BDK adapter and a host diagnostic client. Both
EDCI and XDCI use the existing passive controller lifecycle. The Nyx
scheduler can select the separate pilot via exoboot/usb-mux-test.bin
(exactly four bytes: little-endian VID, PID). If absent, the previous
passive pilot remains selectable via usb-passive-test.bin. Without
either file the manual EXR path is unchanged.

The protocol uses 536-byte bulk slots. EMH1 opens a link with a nonzero
host-selected generation; EMX1 carries a request; EMR1 replies with
channel, generation, sequence and a 12-byte status/result payload.
Unused bytes must be zero. RX and TX are separately pending, never
resubmitted or reused before completion. Queue saturation returns FULL
without consuming the sequence. The host must read replies and retry
only an explicit FULL. With a stalled physical TX endpoint, further
admission eventually stops: no claim of unlimited independent throughput.
Generation rejects stale frames within a session and immediate reuse
on reconnect; it is not authenticated, durable anti-replay protection.

Only management PING and STATUS have handlers. Other channel requests
and privileged opcodes are denied. No guest I/O, remote input, power
control, installation or network listener is newly enabled. No separate
processor or cross-OS residency has yet been established.

Host acceptance: 200 simulated sessions including concurrent RX/TX,
file saturation, management delivery, FULL retry, malformed padding,
same-generation reconnect, delayed stop and short RX. Python codec:
4 tests including byte-by-byte reply mutation. ARM build passes;
Nyx 503613 bytes (+2720 vs R27), SHA256
e83eeb8ee4b2cca0ea14be2bc15d7878d2479d00558dd34b68481cf53becfdde.
Payload unchanged vs R27. The pilot is not physically tested.
The original void controller shutdown API still does not independently
verify DMA retirement. Keep provisioning disabled until supervised
hardware acceptance. The candidate and prior accepted firmware must
remain recoverable without relying on USB.

Host command, only against explicitly provisioned pilot:
python tools/exoboot/meapi_usb.py --vid 0x1209 --pid 0x0001
The VID/PID are the existing local test identity, not a production
allocation. The new host must not be used with the manual EOC1 mode.
