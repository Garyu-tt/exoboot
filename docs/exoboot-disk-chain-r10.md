# Disk interoperability R10
End-to-end host fixture combines file block source, QCOW2 mapping and
primary GPT inspection with independent source and output buffers.
sgdisk creates a real two-partition GPT image; qemu-img produces both
QCOW2 compatibility versions. All three paths must report identical
partition counts. Corrupted primary CRC must be rejected through both
RAW and QCOW2. No target SD, filesystem mount or guest boot tested.
