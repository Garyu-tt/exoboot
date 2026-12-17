# Root review of the upstream-visual and offline-service delta

Date: 2026-12-17, Europe/Kyiv user context. Scope: the concrete changes after the
first native Windows run and the owner's revised navigation/appearance request.
No application compilation was used to approve this source delta.

## Asset extraction independently reviewed

The desktop-services agent wrote `generate_upstream_icons.py`; root read its
complete extraction and ICO paths independently. The inputs retain upstream
bytes and their original licensing. Root independently fetched the matching
Hekate v6.5.5 font descriptors and symbol definitions and confirmed all four
files match pinned Exoboot byte-for-byte before adopting the external resource
pack. The archive and extracted pack hashes are retained in the asset manifest.

The generator verifies the source manifest, firmware commit, font quality,
complete pack digest, source geometry, descriptor count/offset continuity and
range limits before slicing alpha masks. It preserves the actual BMP alpha
channel and row order, and obtains the double chevron from its original source
construction. It cannot silently substitute a missing glyph. Root viewed the
contact sheet generated from the actual C++ arrays and confirmed readable,
nonempty, correctly oriented icons and the intended double chevron.

The ICO path area-averages the original Brand mask with integer overlap areas.
The scale formula preserves the source aspect ratio inside a centered 7/8 fit;
out-of-canvas ranges are empty and each destination sample is bounded by its
pixel area. RGB comes from the verified EXO_ACCENT source token. PNG stores
straight alpha and proper chunks/CRC; the ICO directory represents 256-pixel
dimensions with the specified zero byte and contains offsets to its seven
frames. No image library or generator executes in the shipped app.

The old unused `resources/exoboot.svg` contained the discarded handmade purple
artwork. A source-reference search showed no consumer; it was removed. The RC
embeds the regenerated ICO and runtime renderers consume canonical alpha data.

## Peer reread of the service-review fixes

The firmware-contracts reviewer found and corrected the offline credential-action
gap: the service rejects Import/Clear before any file/DPAPI operation, and the UI
also disables the buttons and guards handlers before opening dialogs. Root read
the resulting service, main, settings and UI deltas. Startup key lookup/loading,
discovery, opening, status polling and reconnect are all skipped or guarded in
offline mode. Saved device preferences remain in the normal settings object.

After a successfully persisted owner-key replacement, the former in-memory key
and privileged observations are retired before decrypting the new key. Thus a
reload failure cannot leave the old authorization represented as current. Key
changes/authentication failures also clear a future palette snapshot. The
current unsupported-theme adapter clears snapshots instead of claiming Synced.

Settings persist the opt-in with backward-compatible defaults and explicitly
parse all three local theme values. The disconnected note now describes the
selected local appearance rather than incorrectly naming Obsidian for Light or
Windows mode. Host session epochs change on a successful connection and reset
on loss/disconnect; UI palette application requires an exact nonzero match.

The UI author corrected the actual Windows title/accessibility findings using
DefWindowProcW for WM_NCCREATE and native push buttons with NM_CUSTOMDRAW. The
separate visual review covers those changes and the no-more-than-five navigation
invariant. `msimg32` is linked for the native alpha-blend renderer.

## Disposition

No unresolved source blocker remains in this reviewed delta. The full source
digest must be renewed only after the linked reviews and asset verification are
complete. This is approval to build a preview, not a claim of Windows rendering,
live theme synchronization, physical Switch acceptance or standalone recovery.
R21 and the targeted R22 retest remain required evidence.
