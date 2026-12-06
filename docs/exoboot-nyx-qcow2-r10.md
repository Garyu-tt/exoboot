# Nyx disk inspection R10 (#5, #10)
Inspect disks now opens supported standalone QCOW2 v2/v3 files read-only
and interprets the primary partition table using the common block API.
RAW/IMG uses the same partition inspector. VHDX remains unsupported.
Separate 4096-aligned scratch for QCOW2 source reads avoids aliasing
partition output with the QCOW2 bounce buffer. UI reports file size, not
virtual capacity. Primary GPT CRC and ranges are checked; this is not
full image integrity or bootability verification. Use trusted images
checked with qemu-img check. No disk writes, guest attachment, creation
or repair. Physical SD latency, alignment and display require testing.
