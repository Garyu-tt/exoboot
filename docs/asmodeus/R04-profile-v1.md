# ASMODEUS R04 — versioned profile v1

Tracks #265; extends draft #266. This is an independent offline evidence format,
not a validated hardware profile or firmware ABI.

## Contract

- Format identifier asmodeus.profile, version 1, evidence-only status.
- Both original decoded INI texts are preserved; a missing EMC file is distinct
  from an empty file. This does not guarantee original byte encoding preservation.
- Declared SoC and source layout remain unverified legacy metadata. DRAM identity
  and physical frequency are deliberately unresolved.
- Boot fields and EMC records preserve opaque raw values, including zero, empty
  strings, automatic labels and missing values. No numerical translation is
  inferred from labels or undocumented dictionaries.
- Unknown EMC sections and conflicting equivalent labels are reported.
- Source pairing is not proof that the files belong to the same console.
- All output remains non-applicable. No hardware calls or firmware modification.

The wire encoding is deliberately canonical compact JSON. Decoder reconstructs
the derived fields from the original texts and requires exact canonical equality;
this rejects altered derived fields, unsupported versions and duplicate JSON
keys. This is a consistency check, not authenticity, signing or protection
against replacement of the entire evidence bundle. Pretty-printed or reordered
JSON is not accepted by v1. Input limits are enforced during parsing/decoding.

## Reproduction

Run from repository root:

    node tests/asmodeus/test_profile_v1.mjs

Executed with Node.js v22.16.0: 156 checks PASS, including R03 importer integration,
round trips, unknown fields, duplicate labels, malformed inputs, modified derived
values, and version rejection. Synthetic inputs only.

Git blob IDs matched the locally tested files:
- R03 legacy_evidence.mjs: d0308a58a4cfbbff854e445aef11138087a12908
- R04 profile_v1.mjs: 5f6394f9b44201a0822ccf86837f337b23eea360
- R04 test_profile_v1.mjs: 076f1b6753bbcf837fb9bf0d2c56759e9d8e0773

## Next gate

Separate observed evidence from a reviewed native capability catalog, with
explicit board/DRAM identity, units and independently validated semantics.
Audit Minerva/BPMP handoff and MEAPI ownership before introducing any native
translation. Do not apply legacy offsets, inferred voltages or timing labels
directly to hardware. Exact release artifacts and real console snapshots are
still missing; no parity, boot build or physical hardware acceptance claimed.
