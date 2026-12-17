# Exoboot UI Test Matrix

What is verified, how, and what is explicitly not covered.

## Automated, runs on a host

| Suite | Count | Covers | Command |
|---|---|---|---|
| `tools/check_obsidian_visual.py` | 27 | Token values, contrast ratios, row/modal/sidebar geometry, route counts, widget contracts, lifecycle logic | `python tools/check_obsidian_visual.py` |
| `tools/audit_ui_inventory.py` | — | Static inventory of LVGL call sites and settings definitions | `python tools/audit_ui_inventory.py` |

### Cases in the visual suite

| Test | What it proves |
|---|---|
| `test_sidebar` | Route count (12 IDs), five-section column 1 geometry, icon+label, column 2 container and row pitch |
| `test_r2_management_rows`, `test_r2_shell_geometry` | Management rows and shell boxes |
| `test_r3_detail_viewport` | Detail window viewport bounds |
| `test_r3b_service_viewport`, `test_r3c_diagnostic_and_emummc_viewports` | Service, diagnostic and emuMMC viewports |
| `test_r3d_remaining_hardware_details`, `test_r3e_partition_and_theme_viewports` | Remaining detail pages stay in bounds |
| `test_r3f_nested_selection` | Nested selection unwinding |
| `test_r3f_runtime_detail_lifecycle` | Detail stack lifecycle under a mocked LVGL — **skipped** without a compiler |
| `test_r11_shared_operation_review` | Shared operation window contract |
| `test_r3_palette_is_applied`, `test_r13_visual_hierarchy` | Palette and hierarchy invariants, now via tokens |
| `test_r14b_contiguous_platform_rows` | Platform rows are contiguous |
| `test_r68n16`…`test_r68n24` | Keyboard preview, IPMI draft, IPv4 draft, IPMI storage/startup, input origin |
| `test_r68n25_native_release_context` | Native pointer-release context — **skipped** without a compiler |
| `test_r68n38_wlan_draft`, `test_r68n35_saved_wlan_profiles`, `test_r68n4_wlan_snapshot` | WLAN draft and profile presentation |
| `test_r14_legacy_neutral_theme_migration` | `EXO_IS_DEFAULT_THEME` predicate — **skipped** without a compiler |
| `test_palette_contrast` | Every text/background pair reaches 4.5:1 |
| `test_actual_c_renderer` | Boot-logo framebuffer golden hashes — **skipped** without a compiler |

## Known gaps

- **Four host-compiler tests are skipped here.** `cc`/`gcc` from devkitPro
  MSYS2 abort at startup with `couldn't create signal pipe, Win32 error 5`.
  The suite reports `OK (skipped=4)`; that is not an endorsement of the
  skipped logic. Only the MSYS2 runtime is affected вЂ” `arm-none-eabi-gcc`
  and `aarch64-none-elf-gcc` both run, so this blocks host harnesses only.
- **No framebuffer or screenshot regression** for any screen except the
  boot-logo hashes, which are themselves skipped here.
- **No physical hardware acceptance.** Font metrics, panel rotation, Joy-Con
  focus traversal and actual touch targets are unverified on device.
- **ARM build is performed, but by a checked-in driver.** `make` from MSYS2
  cannot start, so `arm-none-eabi-gcc` is invoked with the exact Makefile
  flags, include set and link line. The result (153/153 objects, link rc=0,
  `output/nyx.bin` 606309 bytes) is a real cross-build, but it is not the
  `make all` target and must be re-run through `make` wherever that works.

## Input coverage

| Input | Verified |
|---|---|
| Touch | Not on device |
| Joy-Con / controller | Not on device |
| Mouse | Not on device |
| Remote pointer (KVM/IPMI) | Logic only, via mocked release context |
