# EXR EDCI snapshot session R08
Connects existing frame exporter, BDK USB sink and dedicated EDCI enumeration
in a single caller-owned session. Requires explicit consent, exclusive
controller ownership, authorized IDs, stable snapshot and aligned scratch
with complete packet size <= 65536 bytes. Preflight geometry before init,
send ordered packets, check cancellation and suspend between transfers,
always tear down after init attempt (controller-only cleanup on init failure).
No UI activation, default IDs, input or XDCI support. Cancellation is not
instant during blocking BDK operations; existing enumeration timeout applies.
Host tests mock BDK init/enumeration/send/teardown and verify abort/error
paths. Physical transfer and cleanup still require validation.
