# Frame export R05 (#11)
Classic Home -> Save EXR frame. Explicit local action copies the non-rotated
Nyx screenshot source into owned memory, then serializes a single frame
through the EXR row packet codec to a new timestamped file under
bootloader/screenshots. No existing file is overwritten. Short writes,
sync and close errors are checked; a failed transfer may leave a partial
file. Decode on a computer with tools/exoboot/frame_decode.py.

The generic snapshot exporter accepts a bounded packet sink. It can be
reused for a future USB mode without changing the framing protocol.
The existing BDK usbd.h exposes bulk EP1 transfers and separate EDCI/XDCI
ops; its gadget enum currently supports UMS and HID, not EXR. A new USB
mode requires descriptors, control requests, explicit exclusive controller
ownership, bounded endpoint transfers and reliable teardown. Do not
masquerade as UMS/HID or change their behavior.

No live USB streaming or remote input in this revision. Physical pixel
format, orientation, storage performance and watchdog behavior still need
real-console validation. No flashing was performed by this work.
