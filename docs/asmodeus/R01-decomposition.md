# ASMODEUS R01 — 4IFIR decomposition inventory

Tracking: #265. Status: documentary inventory + host-only reference implementation.
No changes to the boot chain, installed HOS, NAND, MMIO or hardware operating points.

## Evidence rules

D = documented behavior, not source equivalence. E = existing Exoboot code inspected.
U = implementation or equivalence unverified. The 4IFIR package advertises version 2.7;
no exact release archive/hash or matching Cooler3D fork source was acquired in R01.
Blob IDs below identify the documentation inspected, not the firmware.
Do not copy unknown-license dictionaries, proprietary blobs or binary patches.

| Source | Blob ID |
| --- | --- |
| [Composition](https://github.com/rashevskyv/4IFIR/blob/main/docs/COMPOSITION_4IFIR.md) | f33ea036a78bf49b2926c6225bf781332fdebbd7 |
| [Wizard](https://github.com/rashevskyv/4IFIR/blob/main/docs_en/docs/4IFIR_WIZARD.md) | see upstream document; R01 records behavior only |
| [Overclocking](https://github.com/rashevskyv/4IFIR/blob/main/docs_en/docs/OVERCLOKING.md) | see upstream document |
| [EMC Magician](https://github.com/rashevskyv/4IFIR/blob/main/docs_en/docs/EMC_MAGICIAN.md) | c483f9575a7b1a9d922ee69bdff13091239817a3 |
| [Module guide](https://github.com/rashevskyv/4IFIR/blob/main/docs/MODULES_4IFIR.md) | d69a1e737513e7e5e2e574a7c3d938805c392488 |
| [License claims](https://github.com/rashevskyv/4IFIR/blob/main/docs/LICENSES.md) | 4b3636ec5aa1963a0fefc938a7808e7c8dfbf482 |
| [Wizard upstream LICENSE](https://github.com/qret/Ultrahand-4IFIR-Wizard/blob/main/LICENSE) | 519b046cc701565eaf8bb1f35b71e33e1954c99b |

Wizard upstream explicitly distinguishes its configurator from Cooler3D's actual firmware;
its license also flags third-party dictionaries with unclear terms. Public upstream
[sys-clk](https://github.com/retronx-team/sys-clk) and
[Switch-OC-Suite](https://github.com/hanai3Bi/Switch-OC-Suite) are reference projects,
not evidence of the exact fork implementation.

## Separation matrix

| ID | Existing location / behavior (D) | Inputs and outputs | Destination | Gate |
| --- | --- | --- | --- | --- |
| A01 | sys-clk-OC profile hierarchy | app/context/overrides -> per-domain intent | common policy | trace parity |
| A02 | CPU governor + boost | load / lifecycle -> CPU intent | common runtime, OS load adapter | trace parity |
| A03 | GPU governor | workload/FPS -> GPU intent | common runtime + OS adapter | trace parity |
| A04 | LCD governor / AFR | frame cadence / output capabilities -> refresh intent | display backend and OS adapter | panel/dock compatibility |
| A05 | loader.kip CPU/GPU voltage and clock configuration | board identity + operating points | validated boot profile / native runtime backend | source provenance and board validation |
| A06 | loader.kip eBamatic / EMC Balance / Speed Shift | cross-domain policy -> operating point intent | common policy, boot calibration | algorithm U |
| A07 | Hekate fork and memory training | DRAM identity -> trained table | existing Exoboot Minerva | table parity by revision |
| A08 | EMC Magician | frequency and eBal -> timing profile | profile store + native memory backend | live transition U |
| A09 | MC arbitration / adaptive priority | workload -> memory QoS | native runtime backend | source and trace parity |
| A10 | fan curve | temperatures -> cooling request | common thermal policy + existing fan backend | retain native protections |
| A11 | charging limit/current / bypass | charger/battery state -> charging request | native power backend | retain charging protections |
| A12 | voltage/current/temperature/clock telemetry | sensors -> typed samples | shared MEAPI/HAL | verify units and validity |
| A13 | Wizard config/backup/reset | settings -> persistent snapshot | Exoboot/Nyx profile management | versioned reversible storage |
| A14 | ReverseNX and app identity | physical and logical mode/title | thin HOS adapter | distinguish actual power state from game mode |
| A15 | FPSLocker/SaltyNX/Status Monitor | application cadence and app behavior | OS-side optional clients | application-level changes not portable |
| A16 | Ultrahand/overlay | user requests and display | optional OS client; Nyx/MEAPI alternatives | no mandatory overlay |
| A17 | Latitude UI, file transfer, updater, other homebrew | unrelated functions | outside ASMODEUS; leave untouched | separate scope |

### Micro-Enhance coverage: 41 documented fields

Group by semantic destination, not by original binary layout. All are D/U until exact
implementation and dependencies are established. Some documentation is ambiguous.
No raw value ranges or register recipes are imported.

| Field IDs | Documented function class | Proposed owner |
| --- | --- | --- |
| p0, p3, p4 | eBal derived timing modes | memory profile/calibration |
| p1, p2, p14, p15 | frequency/transition behavior | native memory backend |
| p5–p10 | timing adjustments | memory profile/calibration |
| p11, p12 | power-saving / enhancement | native memory backend |
| p13 | diagnostic feature gating | local diagnostics |
| p16, p17 | timing and latency behavior | memory profile/calibration |
| p18 | eBamatic stage | common policy |
| p19, p21 | GPU voltage coupling | cross-domain profile |
| p20 | memory rail coupling | cross-domain profile |
| p22 | environment compatibility | OS adapter, evaluate removal |
| s0–s5 | arbitration and refresh subtimings | memory backend |
| s6, s7 | memory performance / DVFS | memory backend |
| s8 | efficiency stage | common policy |
| s9 | clock noise / signal quality | platform backend |
| s10–s12 | timing / refresh scaling | memory profile/calibration |
| s13 | CPU vs GPU priority | common QoS policy |
| s14, s15 | transition policy | native DVFS backend |
| s16 | stage E base | memory profile/calibration |
| s17 | data bus inversion | memory backend |

Legacy inputs: /config/4IFIR/config.ini, /config/4IFIR/emc_timings.ini,
Wizard backups under /atmosphere/kips/.bak/, loader.kip settings segment.
Preserve originals. Migration is offline/import-only until a versioned parser and
round-trip fixtures exist. No edits to the active KIP or installation.

## Exoboot reuse (E)

- [bdk/mem/minerva.c](../../bdk/mem/minerva.c): initialization, DRAM identity,
  training and frequency changes; different Erista/Mariko handling.
  Exact blob ID not recorded in R01.
- [bootloader/l4t/l4t.c](../../bootloader/l4t/l4t.c): L4T loader revision 7,
  distinct T210 and T210B01 BPMP firmware/table paths.
  Blob f4742965feb451f0f4fcc927d93a8598bc572d41.
- [bdk/thermal/fan.c](../../bdk/thermal/fan.c): PWM and tachometer driver.
  Blob 22bddccfae4dd24db54eeb015429f82edc62e59b.
- [bdk/thermal/tmp451.c](../../bdk/thermal/tmp451.c): SoC/PCB temperature driver.
  Blob f93e28e86bb1260d8103cab6ac40313029ca18aa.
- [Makefile](../../Makefile): existing hardware and OS loader objects, no R01
  integration. The host-only header is not part of the firmware build.

MEAPI integration points and resident ownership have not been located in R01:
connector code search returned no matches; this is not proof of absence.

## First extracted contract

`bootloader/asmodeus/profile.h` is a clean, platform-neutral profile resolver,
not a new governor and not a driver. It models the documented precedence and
returns an unvalidated request plus provenance. Candidate mode inheritance is
a provisional explicit interpretation; compare against actual fork traces before
claiming parity. Invalid context returns stock intent, zero means inherit.
No request is applied by this implementation.

Host test:
```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
  -Ibootloader/asmodeus tests/asmodeus/test_profile.c -o /tmp/asmodeus-profile-test
/tmp/asmodeus-profile-test
```
Expected: 165 checks. These cover four domains, eight dock/charger combinations,
inheritance, temporary priority, invalid input and null profiles. Not hardware tests.

## Migration gates

1. Acquire exact release manifest, file hashes, matching source and license provenance.
2. Record stock and 4IFIR baseline telemetry/behavior on user-owned test hardware.
3. Compare profile precedence, then isolate typed boot configuration and memory profiles.
4. Locate MEAPI lifecycle and negotiate a single owner per resource; retain native
   drivers if no supported resident mechanism is available.
5. Validate each replacement separately, including boot, dock/undock, sleep/resume,
   sustained workload, error and recovery. Only then remove the redundant module.
6. Defer all new performance algorithms until behavioral parity is demonstrated.

No runtime residency, exact 4IFIR parity, hardware performance, or completed Horizon
cleanup is claimed in this revision.
