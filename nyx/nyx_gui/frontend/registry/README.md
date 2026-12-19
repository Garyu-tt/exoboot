# Obsidian UI registry Р В Р’В Р В РІР‚В Р В Р’В Р Р†Р вЂљРЎв„ўР В Р вЂ Р В РІР‚С™Р РЋРЎС™ R04

The runtime sidebar route table is now separate from its renderer. IDs, order and legacy actions are preserved. The flat row style is shared by the sidebar, page actions and boot/detail rows. This revision intentionally retains the eight existing runtime routes; the proposed twelve-section hierarchy is not yet wired.

Run `python tools/audit_ui_inventory.py` at the repository root to generate the static widget inventory. This is a source-call inventory, not a complete semantic or runtime interaction graph. Legacy factories and dynamic instances require further mapping. Next: map each native action and settings binding to a stable control ID, group routes into the target sections, and migrate controls incrementally with persistent detail navigation. No change to hardware operations is required.

Validation: 26 source route checks and 6 geometry/palette checks passed; ARM Nyx build passed (527357 bytes). Physical screen and Joy-Con acceptance remain pending. This branch is based on 40ed4d99, without uncommitted changes from the original worktree.

## R05

setup_settings.inc contains the 14 existing setting definitions, stable IDs, native bindings and handlers. Three boolean settings use the reusable widgets/toggle.h indicator with a single full-row input owner; the autoboot picker remains a selection action. The audit schema now includes the declarative settings inventory. No configuration format changes.

Validation: 27 source route checks and 6 geometry/palette checks passed; Nyx ARM build 527941 bytes. No physical UI validation or installation yet.

## R06

Shared select, slider and tab styles are used by Setup Utility. Three choice rows show a distinct right-aligned value and retain cycle-on-press actions; boot delay retains its native dropdown, backlight retains native slider and step actions. Each persistent setup subsection has direct tabs to the other subsections. Current tab has an underline; no additional settings are written.

Validation: 29 route checks and 6 geometry/palette checks passed; Nyx ARM build 528917 bytes. Physical display and input acceptance pending.

## R07

The shared overlays/modal.h and overlays/exo_modal.c own modal construction and styling. Seven existing constructor sites now use the shared scrim, panel and button styles: reload, reboot destination, OFW warning, power off, unsaved options, SD warning and setup discard/defaults. Native button maps, disabled flags, callback identities and parent ownership are retained. The setup confirmation still carries its original free_num payload. Other modal workflows remain unchanged until individually audited; no global macro overrides LVGL.

Validation: 30 route checks and 6 geometry/palette checks passed. Nyx ARM build 528917 bytes, both exo_modal symbols present in the linked ELF; physical display, controller input and installation not yet verified.

## R08

Shared Progress and Status presentation components are used by eMMC backup/restore, emuMMC creation, storage benchmark and Linux flasher progress. Native range, values and backend operations are unchanged; eMMC phase colors remain distinct. MEAPI passive states have explicit neutral/busy/active colors; unavailable WLAN remains unavailable. Arbitrary session messages are neutral, not guessed. Partition allocation preview bars retain their existing styles.

Validation: 31 route checks and 6 geometry/palette checks passed; Nyx ARM build 531461 bytes. Physical display and input acceptance pending.

## R09

FilePicker styles are shared by the native payload list and file-based emuMMC selection. The exact native filename, callback and mount behavior remain intact. Empty payload directories have an explicit message. Wizard presentation is shared by partition scheme selection and partition review; all original warning text and native branch conditions remain. The pre-existing cancellation return after deleting the modal now correctly returns LV_RES_INV. No partitioning or payload execution was performed.

Validation: 32 route checks and 6 geometry/palette checks passed; Nyx ARM build 532141 bytes. Hardware acceptance pending.

## R10

The primary router is now two columns over the existing 12 route IDs. Column 1
is exactly five sections (`EXO_UI_SECTION_COUNT`), evenly stacked over the
592px content band, each an icon above its own label and with no background
plate; the glyphs are LVGL primitives, not image assets. Column 2 is a separate
transparent container (`exo_nav_column`) rebuilt from this registry on every
section change, so it can never list a route the table does not contain.

Every `EXO_ROUTE` now carries its section instead of a text group heading. The
page ID set is unchanged, `_exo_sidebar_route` is untouched, and switching
happens on press only. `_exo_sync_section` re-aligns both columns when the
tabview changes page from anywhere else. No hardware operation changed.

Validation: `check_obsidian_visual.py` 27 tests OK (4 host-compiler harnesses
skipped); Nyx ARM build 153/153 objects, link rc=0, `output/nyx.bin` 606309
bytes. Physical display and input acceptance pending.
