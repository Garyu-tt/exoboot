# R02 segmented image foundation (#10)
Logical image = ordered, caller-owned block devices with identical sector geometry.
Supports read/write spanning part boundaries, read-only mode and flushing all
parts even after an error. Requires explicit writable opt-in and rejects nested
segment adapters, overflow, incompatible geometry and unsupported writes.
No atomicity across parts. Never attach physical devices or aliases here.

New image namespace: exoboot/disks/<simple-name>.img/.raw/.qcow2/.vhdx and
exoboot/iso/<simple-name>.iso. Classification is syntactic, not validation of
image headers or filesystem identity; QCOW2/VHDX remain unimplemented.
Legacy emuMMC is unaffected. This is the backend for future ordered FAT32
split files; no auto-discovery, file opening or SD writes are introduced.
Next: manifest and exact file sizes, exclusive lifecycle and target SD tests.
