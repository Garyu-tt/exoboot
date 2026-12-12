# R27 — centralized preboot USB arbitration

All four existing BDK clients (UMS, HID, manual EXR and passive EXR)
now acquire the single controller through meapi_usb_request(). Passive
discovery has a distinct owner. Foreground clients can request its
quiescence, but cannot displace another foreground owner. Acquisition
fails unless the previous owner has released its lease. Invalid
requests and failed quiescence do not change ownership. GUI tools no
longer explicitly suspend discovery as part of their USB callbacks.

This reuses the existing single-threaded gadget lifecycle and preserves
the manual recovery route. It is not simultaneous USB multiplexing,
a cross-processor arbiter, or an OS-independent USB controller yet.
The hardware stop callbacks still return void; verified DMA shutdown
is required for future automatic deployment. The R26 pilot remains
opt-in and read-only; no network listener or new privilege.

Host arbitration: 1000 simulated handovers, 13000 checks, plus existing
session regression. ARM build passes, Nyx 500893 bytes (+232 from R26).
SHA256 fcbe336dfc36c26fe042643e23b10e2af8741d786d0d3b89c4d23948ec3ac53b.
Payload unchanged from R26. Physical handover and reconnect unverified.
Next: endpoint allocation/queue broker, composite transport and
guest-side IPC adapters; preserve management channel while servicing
other logical clients, then verify on the second processor.
