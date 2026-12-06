# Real-media AHCI fixture R18
Host integration uses qemu-img to produce standalone QCOW2 v2/v3 from
a sparse RAW file and xorriso to generate a real ISO9660 volume. The
two-port controller reads both via guest RAM command tables and MMIO;
disk sectors are compared byte-for-byte to RAW and the optical primary
volume descriptor to the ISO source. Verifies PRDBC and shared IRQ.
Read-only fixtures, no actual firmware, guest CPU or installer execution.
This test does not validate guest OS driver compliance.
