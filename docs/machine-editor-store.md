# Machine draft storage transaction (opt-in, no GUI binding)

Uses the existing FAT config_commit helper. Validates the complete draft and
original byte snapshot; claims exclusive mounted FAT access; checks for edits
since the read; creates a reserved .exo.tmp stage without overwriting any
existing stage; writes, syncs, closes and reads it back; rotates the previous
generation to .exo.bak and verifies both committed and backup files.

The .exo.tmp and .exo.bak suffixes are reserved for each machine INI.
Uncertainty, occupied stage, missing primary or incompatible backup require
manual inspection; no automatic retry or forced cleanup. The baseline remains
caller-owned. A successful release is required before reporting success.

This is not power-loss-atomic FAT storage. Mock failures happen before each
operation, not during a torn sector update. Production UI Save remains
disabled until exclusive SD ownership, card identity, host USB exclusion,
and runtime recovery from a missing primary are qualified. No SD writes
are triggered by opening the GUI. No HOS/NAND or boot-path changes.

Host test:
```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -Itests/config_commit_mock -Ibdk tests/test_machine_profile_store.c -o /tmp/test-machine-store
/tmp/test-machine-store
```
