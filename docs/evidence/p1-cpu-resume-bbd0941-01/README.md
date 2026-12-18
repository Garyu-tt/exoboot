# Actual Switch CPU checks — 2026-12-18

The existing USB capture sent a once-only test command to Switch
NXV-2889FE3E-2FFA0E, ARM64 boot ID
6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6. Device start 19:48:47 UTC,
end 19:48:49 UTC. All five result codes are zero. Tests execute the reference
engine and generated AArch64 code on the physical console.

Source: Skrillex remote ac016239697f56ff6284000f7d8c20c1becd838d,
local 893bec3e17c60690d88ccb53e1192ff903d7dec0, identical tree
4f4e9dbc4a046b8660a04272b4b6baacaead9fc5. Later source additions are not
retroactively covered by this packet. MANIFEST.json pins each actual binary.

x87: 121,798 guest cases, 140 controls, reference digest previously checked
against actual AMD64 instructions. The ARM target has no native x87 oracle.
SSE: 3,584 arithmetic/exception cases per engine, precise exception delivery
and handler/IRETQ/retry. MMX: 10,383 memory cases and 5,921 LOCK cases per
engine. Environment restore/save controls also pass. See original logs.

This is instruction execution evidence, not whole Linux/KDE, a guest frame,
complete ISA qualification, accelerated desktop or cold-boot acceptance.

Original export results-02.tar.gz: 2,641 bytes, SHA256
9e7b1e3107ca97f03c5212758093f60de50c9c0de1d83b8a07837a03573bb1e1.
The archive is retained on the console under
/run/p0/p1-cpu-resume-bbd0941-01/export and on the laptop in the corresponding
p1-cpu-resume-bbd0941-01 directory. Extracted original texts are committed
here; result-sha256.txt independently verifies results.tsv and all five logs.
The first export attempt failed because tar could not find external gzip;
its empty file is preserved and is not accepted as evidence. The second used
BusyBox tar and gzip separately and matched SHA256 after USB transfer.

No SD writes, A-slot changes, common IPL changes, USB reconfiguration or
second serial owner occurred. Original S31 COW and logs are preserved.
