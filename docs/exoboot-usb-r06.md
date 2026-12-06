# EXR USB integration R06 (#11)
Added an outbound packet sink against the actual BDK usb_ops_t contract.
Requires explicit local consent and a dedicated, already configured
interface owned by the caller. It does not initialize a controller.
Uses bounded synchronous EP1 IN transfer, aligned DMA buffer and validates
total packet size (header included). Sticky failure stops further sends
after timeout, malformed packet or short transfer. The caller must tear
down the controller on failure. No UMS/HID fallback or remote input.

## Audit: requirements before enabling a real EXR gadget
- bdk/usb/usbd.h: enum currently UMS and two HID types. EDCI silently
  truncates oversized writes; cap the COMPLETE EXR packet at 65536 bytes,
  not 65536 payload plus 16 header bytes. Buffer alignment 4096.
- bdk/usb/usbd.c: configuration descriptor selection around line 972
  treats all non-UMS as HID; interface GET_DESCRIPTOR around 1230
  uses an ordinal HID comparison. Enumeration around 1410 needs a
  dedicated descriptor selection and explicit rejection of unknown types.
- bdk/usb/xusbd.c: similar descriptor selection around 1544, ordinal HID
  checks around 1802 and 2051, endpoint context setup around 516/605.
  Audit all class requests and endpoint initialization in both drivers.
- bdk/usb/usb_descriptors.c: separate vendor-specific descriptor with
  legitimate VID/PID allocation, bulk endpoints and correct speed/OS
  descriptors. Do not impersonate existing UMS/HID devices.
- Existing enumeration can take up to 90s (XDCI). Establish bounded local
  cancellation and ownership/teardown before adding a Nyx launch action.
- EDCI synchronous bytes_written is reported as requested length on
  success. Mock test cannot prove actual wire integrity; validate on
  both hardware controller families and test cancellation/disconnect.
- Future exporter call must use total scratch capacity <= USB_EP_BUFFER_MAX_SIZE.
- No descriptor, enumeration, physical USB transport or runtime integration
  is enabled in R06. Host tests mock only the transfer operation and compile
  against the real BDK header; ARM compile checks target types.
