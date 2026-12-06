# USB host snapshot R07
Experimental read-only PyUSB client for the future dedicated EXR interface.
Requires PyUSB and its native USB backend installed by the operator, plus
explicit authorized VID/PID and an already configured device. Refuses
ambiguous devices and interfaces, requires vendor class ff/00/01 and EP1
bulk IN/OUT layout. Never sets configuration, detaches a driver, sends
application commands or overwrites an output file. Receives one complete
snapshot with a deadline and byte limit. CI uses mocked reads and interface
descriptions; no physical USB tested. The device-side gadget is not yet
registered and this tool cannot connect to current UMS/HID modes.
