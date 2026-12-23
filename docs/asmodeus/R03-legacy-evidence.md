# ASMODEUS R03 — offline legacy evidence importer

Tracks #265; extends draft #266. No hardware access or KIP modification.

## Evidence
Pinned [Wizard generator](https://github.com/qret/Ultrahand-4IFIR-Wizard/blob/00ae49573b40c9a0b7f5a7dc76c2c47c67350419/scripts/generate.mjs), blob 43b2a954af802b22cc82b1e489b42bdfdc5da25f, documents the Meta revision and kipver keys, Fields section, EMC section labels, and separate eVDQ/eVD2 values. The generator distinguishes the E-state base-clock section used by 2.6+ from the S-state section used by 2.5. A section label is not an exact physical clock or evidence of a validated board configuration. Source: generator lines 46–75, 1819–1820, 3453–3454, 4058–4059. The [NOTICE](https://github.com/qret/Ultrahand-4IFIR-Wizard/blob/00ae49573b40c9a0b7f5a7dc76c2c47c67350419/NOTICE.md) distinguishes the GPL-covered generator from firmware and value dictionaries of uncertain provenance. No offset dictionary or firmware code copied.

## Implemented
tools/asmodeus/legacy_evidence.mjs: conservative INI reader; retains original text, case-sensitive sections and opaque values; rejects duplicate sections/keys, invalid lines, NUL and oversized inputs. Wizard snapshots identify revision and retain layout as an opaque token, including unrecognized layouts. EMC snapshots retain section names, derive label semantics only, preserve unknown sections, distinguish missing from explicit zero/auto. All output is explicitly non-applicable. Does not infer physical clock, DRAM identity, units, field offsets or firmware generation. Original text preservation is not byte-level file preservation if a caller decodes or normalizes input before invocation. No serializer, active configuration edit, or boot/runtime integration yet.

## Acceptance
74 checks passed in a JS runtime against the same function definitions subsequently committed. Source and test contents were fetched back and compared exactly. Reproduction: node tests/asmodeus/test_legacy_evidence.mjs. The Node CLI itself was not run in this session. Fixtures are synthetic, not extracted from a device.
Source blob d0308a58a4cfbbff854e445aef11138087a12908.
Test blob b0fa2f647bb3164afd261ae3a8a23de4f7d82403.

## Next gate
Obtain authentic, version-pinned Wizard and EMC snapshots; validate syntax and metadata, identify the exact revision and DRAM provenance, build a normalized versioned profile with explicit evidence status. Resolve physical clock from trusted board tables independently of legacy labels. Locate MEAPI ownership and lifecycle before planning runtime integration. Keep native protections and current HOS components until parity is demonstrated.
