# Obsidian UI registry — R04

The runtime sidebar route table is now separate from its renderer. IDs, order and legacy actions are preserved. The flat row style is shared by the sidebar, page actions and boot/detail rows. This revision intentionally retains the eight existing runtime routes; the proposed twelve-section hierarchy is not yet wired.

Run `python tools/audit_ui_inventory.py` at the repository root to generate the static widget inventory. This is a source-call inventory, not a complete semantic or runtime interaction graph. Legacy factories and dynamic instances require further mapping. Next: map each native action and settings binding to a stable control ID, group routes into the target sections, and migrate controls incrementally with persistent detail navigation. No change to hardware operations is required.

Validation: 26 source route checks and 6 geometry/palette checks passed; ARM Nyx build passed (527357 bytes). Physical screen and Joy-Con acceptance remain pending. This branch is based on 40ed4d99, without uncommitted changes from the original worktree.
