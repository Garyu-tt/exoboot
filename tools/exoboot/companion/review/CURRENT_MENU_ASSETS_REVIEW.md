# Current Exoboot navigation asset review

Source-only delta; no application or firmware compilation.

The exact current Exoboot UI menu masks from commit `46b741f4f51efd6525c22e1aa53caa2538a34815` are appended after the existing twenty Icon values. Source C/SVG/license notices and route enum are copied byte-for-byte and pinned separately from the baseline assets. The generator validates seventeen unique designated entries, original IDs, keys, dimensions and hashes, then expands high-nibble-first alpha4 by 17. No source geometry is regenerated.

API: `assets::MenuIcon(unsigned route_icon)` maps original route IDs 0–16 to enum values 20–36. Invalid IDs produce an empty GetIcon. Consumers must size caches for all 37 entries. The first twenty mappings and pixel extraction are unchanged. The first eighteen checked-in provenance entries were compared with HEAD byte-for-byte; Charge and StorageSd retain their previous frozen mapping.

Deterministic generation and `--check` passed: 37 masks, 109,150 alpha bytes. Original executable ICO remains `f1266e581bb4b831a75866571aa8cebe106c2686c0e4460a14e6ffdeaae43700`; full ICO provenance equals HEAD. Source resource licensing retains ISC/Lucide for the new masks and GPL notices for the project/registry.

| File | SHA-256 |
| --- | --- |
| `scripts/generate_upstream_icons.py` | `58d77463dc78eb2bd58aa3476b2a269d5dbc68501da1c8f876ce660f64b1abef` |
| `include/companion/upstream_icons.hpp` | `a38fc8602d9e9c79ad0dfd1754d0a2974ecd3f4cb2f3047daac2ac13dc6500fb` |
| `include/companion/generated/upstream_icon_data.hpp` | `706deb44006dc9da243d4a8cb9979b6d51e55a7352a1f5193884b481c40cc260` |
| `resources/upstream/LATEST_UI_MANIFEST.json` | `31363332c90fe41328af0c9bfd525cc1b503709da2514c2616e4709ed1928c10` |
| `resources/upstream/ICON_ATLAS_MANIFEST.json` | `659083a27dc4ec1eda11a0477e5e9c4505a0c3102cc3aefd15af00460bf385de` |
| `resources/upstream/README.md` | `6f0dabb221b4e3715d67252f9039336a7ab22f189dcd482d0aae2d8d1ed5e326` |
| `resources/exoboot.ico` | `f1266e581bb4b831a75866571aa8cebe106c2686c0e4460a14e6ffdeaae43700` |
