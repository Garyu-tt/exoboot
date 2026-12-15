# ASMODEUS R05 — native capability discovery, first adapter

Tracks #265 and draft #266. Read-only preboot contract and native Minerva
adapter candidate; not linked into the production bootloader yet.

## Source audit

Pinned starting HEAD 407ede7626ea58ea194bdf9b038bc03bf79cfbad.

- bdk/mem/minerva.h (a0611c1892619e8f39f95c1b26b831b97bef6fd8):
  table capacity 11, table/count getters.
- bdk/mem/minerva.c (7e9aa925e301429e280f25544afc7c5c15b3c98d):
  Mariko uses no_table mode. Both getters explicitly return unavailable in
  that mode. L4T preparation also changes and trims the table, so a reader
  must not run concurrently with training or handoff.
- bdk/mem/mtc_table.h (7802280c900f99ffcf5e875a6a2d39bdcdfced41):
  rate_khz and trained fields are present.
- bootloader/l4t/l4t.c (f4742965feb451f0f4fcc927d93a8598bc572d41):
  separate T210B01 firmware/table path. No common runtime BPMP management
  service is proven by the presence of this loader.
- bdk/soc/bpmp.h (1864538e6219635edddbe614d53d16ba7397c8ff):
  boot BPMP-Lite operations, not an OS-independent runtime DVFS API.

## Contract

capability.h exposes unavailable, read-only and invalid snapshots. Each
point reports observed rate and raw training marker, never a permission
to apply that point. No legacy values or frequency labels are translated.
The snapshot rejects zero rates, duplicates, oversized counts, missing
readers and incomplete reads. No partial result escapes on failure.

minerva_reader.h is a candidate native adapter using existing BDK getters.
It checks the actual chip ID and reads only on an explicitly ready Erista
preboot path. Mariko, unknown SoC, handoff and runtime remain unavailable.
The caller must establish Minerva initialization, valid table lifetime and
exclusive serialized access before calling; the readiness flag alone is not
proof of these properties. The adapter is not yet called by Nyx or the boot
chain. There is no MMIO, clock or voltage write added here.

ZEPHYR should present capability states rather than assume a feature is
available; a read-only snapshot does not enable controls. MEAPI ownership
and runtime lifecycle must be established separately.

## Acceptance

Executed locally with C11, strict warnings, AddressSanitizer and UBSan:

    cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
      -Ibootloader/asmodeus tests/asmodeus/test_capability.c -o /tmp/as-cap
    /tmp/as-cap
    cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
      -Ibootloader/asmodeus -Itests/asmodeus/stub \
      tests/asmodeus/test_minerva_reader.c -o /tmp/as-minerva
    /tmp/as-minerva

1480 capability assertions and 100 mocked native-adapter assertions passed;
all seven code/test/stub blob hashes matched the locally tested inputs.
The second test intentionally uses minimal fake BDK headers and mocked
functions. No full target compile, physical read or boot behavior is verified.

## Next gate

Locate exact boot lifecycle callsites, add a serialized read-only consumer
and compile against actual BDK headers/target toolchain. Establish a separate
supported Mariko provider, then publish the capability interface to MEAPI
and ZEPHYR. Preserve native ownership and stock behavior. No OS cleanup or
hardware tuning is authorized by the existence of a snapshot.
