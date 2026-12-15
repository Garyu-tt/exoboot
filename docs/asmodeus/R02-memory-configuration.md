# ASMODEUS R02 — memory configuration separation

Tracking #265; stacked on draft #266. Host-only structural model, not an importer
or hardware configuration. No change to the firmware build or HOS installation.

## Evidence

| Inspected source | Blob |
|---|---|
| [Wizard timing guide](https://github.com/qret/Ultrahand-4IFIR-Wizard/blob/main/Guides/en/09-timings.md) | 1ce5cb53dc0d6a0a2723e73d767f6c7fad8cd3a6 |
| [Wizard backup guide](https://github.com/qret/Ultrahand-4IFIR-Wizard/blob/main/Guides/en/10-profiles.md) | 40fc8aea4c45886bca074ae8b87c2eb123852fc8 |
| [Wizard field reference](https://github.com/qret/Ultrahand-4IFIR-Wizard/blob/main/Guides/en/13-reference.md) | 170edb3f9c39e7814334569107a55426013e4b79 |
| [Minerva API](../../bdk/mem/minerva.h) | a0611c1892619e8f39f95c1b26b831b97bef6fd8 |
| [Minerva implementation](../../bdk/mem/minerva.c) | 7e9aa925e301429e280f25544afc7c5c15b3c98d |
| [L4T loader](../../bootloader/l4t/l4t.c) | f4742965feb451f0f4fcc927d93a8598bc572d41 |

The guide describes two independent memory tuning layers: eight coarse boot
parameters plus pMeh/sMeh, and per-memory-clock/eBal live records. Wizard
backups do not include Magician timings or the current per-profile VDDQ/VDD2
values. Legacy backup versions may omit other fields; a missing value must not
be silently converted into zero or a factory value. The guide also reports
uncertain interdependence between some coarse timings; do not assume independent
effects.

## R02 representation

- Boot memory: 8 coarse fields, 23 primary and 18 secondary fields, each with
  explicit presence. These are opaque source values, not register values.
- Live EMC: exact key of frequency in kHz plus balance, scoped by SoC, DRAM ID
  and source-layout identity; separate optional rail fields. Layout identity
  is a nonzero caller-provided token, not yet derived from a firmware artifact.
- Explicit found/missing/ambiguous/invalid lookup. No automatic profile
  substitution across SoC, DRAM, source layout, frequency or balance.
- This key is for offline evidence matching, not proof of board identity or
  hardware compatibility. Per-unit calibration and board identity remain
  necessary before any application of settings.
- Exact live timing dictionary, actual section naming, serialized schema and
  signed/encoded legacy value meanings are unverified. No parser or full
  lossless import is claimed, and C struct layout is not an on-disk ABI.

## Exoboot connection points (research only)

| Existing API/path | Role | Required before integration |
|---|---|---|
| minerva_prep_boot_hos | HOS boot-specific memory handoff | Determine what native drivers reinitialize |
| minerva_prep_boot_l4t | L4T training and table preparation | Confirm SoC-specific table compatibility |
| L4T BPMP configuration | Mariko firmware handoff | Confirm supported interface/lifecycle |
| L4T RAM config parser | Existing launch configuration | Keep legacy keys distinct from ASMODEUS evidence |
| MEAPI | Shared management service | Locate actual resource ownership and lifetime |

Do not map 4IFIR setting indices or eBal directly onto Minerva options.
Their numerical meanings are not established to be equivalent. Native thermal,
memory and electrical protections remain authoritative. No new runtime owner
or hardware backend is introduced by R02.

## Reproducible host acceptance

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
  -Ibootloader/asmodeus tests/asmodeus/test_memory_profile.c -o /tmp/as-memory-test
/tmp/as-memory-test
```

Executed locally: 105 assertions PASS (48 lookup combinations with two checks
each, plus nine explicit checks); ASan/UBSan reported no errors. Git blob
identities of the tested and committed code matched:
memory_profile.h 79a28e2047c2379feb49542d57c2d225490cb823;
test_memory_profile.c d160471a947a0b80701e6209b29167b14547a066.
The initial strict compilation exposed a signedness warning in the test,
which was corrected before this successful run. No target build or physical
tests performed.

## Remaining R02/R03 work

Acquire a version-pinned original release manifest and representative lawful,
redacted configuration snapshots (Wizard backup + EMC Magician file).
Validate exact grammar and semantic mapping with fixtures, preserve unknown
entries and original bytes, reject ambiguous layouts. Only then implement
a versioned offline importer, and independently validate the hardware
translation for each native backend. MEAPI and resident lifecycle discovery
remain separate gates. Never remove HOS components before replacement parity.
