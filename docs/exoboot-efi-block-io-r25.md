# EFI Block I/O R25
Revision-1 protocol/media table serialization, fixed disk or optical
attachment, marshaled ReadBlocks/WriteBlocks/FlushBlocks/Reset. Checked
guest RAM, bounded caller-owned bounce buffer, media ID and sector
geometry validation, explicit writable opt-in. Optical always read-only.
Fixed attachment and serialized access; no hotplug, reset hardware,
asynchronous I/O, protocol trap registration or UEFI execution.
No firmware media changes; host fixture only.
