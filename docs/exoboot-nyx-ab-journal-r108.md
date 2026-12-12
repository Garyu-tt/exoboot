# R108 - fault-qualified A/B journal transitions

The previous loader treated transient read errors like corrupt records,
potentially selecting stale metadata when the newest record was merely
unreadable. Distinguish absent, torn/invalid and I/O-uncertain records.
On I/O uncertainty, reject A/B journal selection and update writes;
the IPL retains its existing legacy recovery route.

Use compare-and-commit for arm, attempt, confirm and rollback. Verify
the proposed transition is exactly one legal state-machine step, reread
the latest journal and compare it against the original observation
before touching the alternate copy. Keep existing sync and readback.
This assumes serialized SD access; it is not a filesystem transaction
or protection from arbitrary FAT corruption. On uncertain commit outcome
the caller must not blindly retry. No journal format change.

Host FatFs mock: fault at each of 13 commit I/O calls, all six read
calls, short read/write, torn records, stale/illegal transitions,
ambiguous and absent journal checks PASS. Offline inspector likewise
distinguishes I/O errors; provisioning tests PASS. Native builds:
IPL 110840 bytes, Nyx 599653 bytes. Existing warnings remain.
No deployment or hardware watchdog activation. Physical rollback under
power loss, independent reset recovery and Safe build remain unverified.
R107 deployment block was not retried. Hosted CI not checked.
