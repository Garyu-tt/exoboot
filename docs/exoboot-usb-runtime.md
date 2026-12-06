# Exoboot USB runtime

## Implemented preboot architecture

- UMS and HID acquire the same cooperative gadget lease.
- Controller selection stays with existing EDCI/XDCI drivers.
- Each gadget loop has a transaction/report service step; the public entry points remain synchronous.
- Storage ownership and existing eject rules remain unchanged.

## Not a background service yet

A single BOT transaction can still wait for endpoint transfers and storage operations, including an unbounded completion path. HID also uses synchronous endpoint operations. Calling these service steps from the LVGL scheduler would stall it. Do not do so until the transport exposes separately qualified start/poll/finish/cancel operations with bounded work, explicit DMA buffer lifetime and timeout recovery. EXR and any direct controller users must be included in a common ownership policy before claiming exclusive control.

## OS handoff

Keeping a USB cable connected is not equivalent to keeping a service alive. The native OS may reinitialize USB, DMA, clocks, power and memory. The preboot stack currently tears down its gadget and does not own resources after handoff. A persistent service requires an OS-supported integration or a separately isolated execution environment with a documented resource and memory ownership contract. No controller may have two owners; no simultaneous host and local writable mounts of the same filesystem are permitted.

Qualify independently on T210 and T210B01: enumeration, cancellation, disconnect, reconnect, write protection, safe eject, timeouts, DMA quiescence and repeated mode switches. Only then consider OS-specific handoff tests. USB-C connector compatibility does not imply Thunderbolt or USB host support.

## Experimental Erista HID integration

The opt-in `make EXO_USB_EDCI_HID_RUNTIME_TEST=1` build routes HID reports on T210 through the runtime scheduler. Normal builds and Mariko use the original HID path. This is a preboot modal loop, not a GUI task or a Horizon service. Do not distribute the lab artifact as the default firmware. Use a spare SD and a known-good recovery payload. Press both volume buttons to request stop; an outstanding DMA buffer must remain reserved until cancellation or completion is confirmed. An unconfirmed stop holds the modal and prevents returning to ordinary boot paths. EP0 processing is deferred during outstanding reports; verify control requests, disconnect, short transfer and cancellation on hardware. UMS remains on its original path.
