# R99 - Nyx A/B slots

Two normal frontend files per storage profile, A and B. Legacy Nyx
and numbered backups remain untouched as migration/emergency recovery,
not part of the rotating update scheme. Native and Safe paths are
separate. The new IPL selects the newest valid of two 88-byte metadata
records, verifies SHA256 of the confirmed slot and any trial image,
and durably decrements the two-attempt trial budget before boot.
Nyx confirms the exact handed-off trial record after the existing
display initialization and two-second health window. An invalid trial
or exhausted attempt budget returns to the confirmed slot. Confirmation
makes the other slot available for subsequent updates. A hung frontend
still requires a reboot; no new autonomous watchdog was introduced.

In A/B mode existing authenticated MEAPI stage writes only the inactive
slot, verifies readback and never touches the confirmed slot. Existing
preflight checks both slots and activation arms the trial in metadata;
no renames or accumulating backup slots. Pending trials and unrecognized
IPL handoff deny new writes. Legacy mode remains unchanged. Two metadata
copies with sequence and checksum protect against torn record writes,
not arbitrary FAT corruption or cryptographic authenticity.

One-time offline migration helper tools/exoboot/nyx_ab_init.py copies
the known-good legacy frontend to A, optionally stages a new B, and
writes metadata last. It refuses existing/partial A/B layouts. Use
only after the new A/B-capable IPL has been installed through the
normal supported route. Initial A may be the older verified frontend;
if B fails and A lacks the new updater, recovery uses the existing
offline SD path. Legacy rescue files remain available. No NAND writes.

Local C state machine tests: both update directions, two attempts,
confirmation, rollback, 88 corrupted-byte cases and 64 state patterns.
Offline provisioning tests 2/2, legacy journal regression PASS.
Native Nyx and IPL builds PASS; actual FAT power-cut tests, physical
A/B boot/rollback, Safe build, hosted CI and full remote update
acceptance remain unverified. R95 still running on Hoag; R98 stage
rejected before migration because a legacy candidate already exists.
No A/B files or IPL deployed on the physical device in this revision.
