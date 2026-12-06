# USB classification R07 (#11)
EDCI/XDCI now use explicit HID classification for the existing gadget
types instead of numeric ordering/truthiness. Both enumerators reject
unknown types before assigning descriptors or entering enumeration.
Existing UMS, gamepad and touchpad behavior is unchanged for supported
types. No new gadget is registered. Firmware build and host class
regression are required; real USB behavior still needs target validation.
Next: separate descriptor and class-request handling for EXR, configuration
completion without HID report or UMS LUN handshake, cancellation and
exclusive ownership. VID/PID allocation must be resolved before enabling
a new physical USB identity.
