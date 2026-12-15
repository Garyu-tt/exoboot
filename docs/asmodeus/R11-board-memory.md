# R11 — board memory observation on Erista and Mariko

Base R10: 90502a032cfd328381093ccd492c7ee257f948ee.
Read-only board identity, not a Mariko DVFS or training-table backend.

## Evidence and integration

- bdk/soc/fuse.c blob cd092418a696bf400031cdd405dec70e569964af:
  native raw DRAM IDs have 5 bits on Erista and 8 bits on Mariko; adjusted
  values can differ due to fallback/override. Range validation does not prove
  installed DRAM part identity or physical compatibility.
- bdk/mem/minerva.c blob 7e9aa925e301429e280f25544afc7c5c15b3c98d:
  Mariko's no_table path does not expose the Erista training table.
- bootloader/l4t/l4t.c blob f4742965feb451f0f4fcc927d93a8598bc572d41:
  separate L4T BPMP firmware/table handoff. Not a preboot runtime provider.

Capture native fuse IDs once after existing initialization for known SoCs.
Do not change native fuse/configuration, clock, training or voltage behavior.
The new board observation is independent of Minerva table availability.
Memory/DRAM view displays raw/effective IDs and reads existing cached
EXO_TM_DRAM_CONFIG_MIB and EXO_TM_EMC_KHZ samples with their freshness state.
Configured capacity is not proof of usable RAM. EMC is a historical sample,
not a guaranteed current rate. No new sampling loop. Erista startup table
remains separate, with scroll controls when needed. Mariko training table
and tuning remain unavailable.

## Actual host acceptance

Strict C11 ASan/UBSan non-PIE test executed locally:
    cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-pie -no-pie -Ibootloader/asmodeus tests/asmodeus/test_board_memory.c -o /tmp/as-board
    /tmp/as-board

148034 assertions PASS: all combinations of 4 SoC values, raw 0..256,
effective 0..35, four assertions each, plus two UINT32_MAX boundary checks.
This is a deterministic host matrix, not hardware validation.
Exact local/committed blob IDs:
- capability.h 0a25abccaf71b517e673368d4da384ee42eeb9a8
- board_memory.h 1b9194b3d0b7304756432977350448915324e83c
- test_board_memory.c 1b3059be8b9571e3262deaf3a8047ea8cefea31b

Updated Nyx files fetched back and compared exactly. No ARM build, CI,
emulator or physical-device test performed in R11. Local arm-none-eabi-gcc
not found; DEVKITARM unset. No firmware deployment or merge.

Next gates: real target build; native UI and both SoC observations; review
current upstream before PR; identify a supported Mariko handoff/provider
interface without reusing unvalidated legacy tuning values.
