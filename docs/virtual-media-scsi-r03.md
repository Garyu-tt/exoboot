# Removable disk command layer R03

Direct-access SCSI subset over the R02 removable slots: INQUIRY, TEST UNIT
READY, REQUEST SENSE, READ CAPACITY(10), MODE SENSE(6), READ/WRITE(10), and
whole-device SYNCHRONIZE CACHE(10). Generation checks reject stale requests;
readonly and media absence return sense codes. Transfer direction and
length are explicit; unsupported commands fail. Ejection still requires
the R02 provider acknowledgement, never a fabricated unmount.

This is a command layer, not USB Mass Storage BOT, USB enumeration,
xHCI/EHCI, a guest driver or actual runtime integration. No guarantee of
Windows/Linux device recognition yet. READ CAPACITY(16), additional SCSI
commands and transport/controller work remain. No HOS support planned.

The regression uses memory-backed synthetic disks only and is included in
virtual-media host CI with sanitizers. No physical device or SD writes.
