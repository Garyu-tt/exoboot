# Three-column UI: architecture and accessibility review

Date: 2026-12-17. Reviewer: desktop-services agent. This is pre-implementation
guidance from the current Win32/D2D source, not approval of the final UI delta.
The native UI author owns implementation and will provide a frozen diff for a
separate peer review. No application compilation or Windows operation is part
of this review.

## Agreed structure

Keep three permanent columns: approximately 120 DIP for five main sections,
244 DIP for the selected section's pages and separated quick settings, and the
remaining width for content. Preserve all twelve existing service-facing pages.

| Main section | Middle-column pages | Navigation count |
| --- | --- | --- |
| Console | Dashboard, Boot, Files | 3 |
| Connection | Connections, Pairing, MEAPI, IPMI | 4 |
| Maintenance | Updates, Modules | 2 |
| Diagnostics | Diagnostics, Notifications | 2 |
| Settings | Settings | 1 |

The main column contains exactly five large items throughout the application.
The middle navigation has at most four. Guest/theme quick settings need a
visually distinct settings area, rather than appearing as additional pages.
There is no reason to hide the main column behind a Back navigation state.
This is a user-requested Companion adaptation, not a claim that the pinned
Exoboot source originally has this exact five-section registry.

## Concrete implementation constraints sent to the author

1. The previous 760-DIP minimum width and fixed action rows over 480 DIP cannot
   simply survive the additional permanent column. Reflow USB, pairing, MEAPI,
   file, module and diagnostics actions when the actual content width is small.
   A larger nominal minimum alone does not cover a small work area at high DPI.
2. Fixed middle-column controls must be excluded from the old page-hide pass,
   page scroll transform and viewport clipping. The previous `position()`
   subtracts `scroll_` from every non-navigation control. Reserve enough middle
   height for both page navigation and quick settings at the minimum height.
3. Header/footer/toast, main clipping, forms and embedded WebView bounds must
   share the new content origin. Continue converting DIP to pixels only at
   native HWND/WebView boundaries. Every visible action must remain reachable.
4. Native main/page buttons remain `BS_PUSHBUTTON` with `NM_CUSTOMDRAW`; quick
   settings retain standard checkbox/combo controls, meaningful RU/EN names,
   keyboard focus, and visible focus indication. There is no custom UIA provider
   or owner-drawn control-role substitution.
5. Set native creation/tab order consistently with left, middle, then content.
   F6 and Shift+F6 should cycle the three regions. Arrow keys move focus within
   a navigation column; Enter/Space activate. Merely focusing a section must
   never dispatch a console command. Handle focus when a section hides its old
   page buttons, and preserve access to content below the scroll viewport.
6. Use an explicit five-entry source-icon map. The old arithmetic mapping
   `Icon::System + section` would select Back for the fifth main section.
7. Richer graphics can use gradients between existing Obsidian surface/active/
   accent tokens, original large symbol masks and the original brand watermark.
   Keep readable text, non-color selection cues, solid system colors in high
   contrast, and reduced-motion behavior. No decorative synthetic telemetry.
8. Gradient brushes and stop collections belong to their render target. Create
   or cache them with target resources, release on target loss/theme change,
   update brush endpoints for card geometry, and keep a solid-color fallback.
   Avoid per-frame gradient allocation for every small decorative rectangle.
9. Preserve guest/transition gates, key/IPMI/autostart/reconnect restrictions,
   and same-session palette validation. Moving a checkbox does not change its
   service authorization contract or make local palette selection a console
   synchronization event.

## Primary documentation consulted

- [Microsoft: standard controls supported by UI Automation](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-controlsupport).
- [Microsoft: creating a linear gradient brush](https://learn.microsoft.com/en-us/windows/win32/direct2d/how-to-create-a-linear-gradient-brush).
- [Microsoft: ID2D1LinearGradientBrush lifetime and resource domain](https://learn.microsoft.com/en-us/windows/win32/api/d2d1/nn-d2d1-id2d1lineargradientbrush).

## Approved source-asset extension

The root requested two existing symbols for semantically correct Dashboard
graphics. `Icon::Charge` and `Icon::StorageSd` are appended after Brand, without
renumbering earlier entries. Their exact source entries are:

| Icon | Source symbol | Font index | Resource offset | Dimensions |
| --- | --- | --- | --- | --- |
| Charge | SYMBOL_CHARGE (E6) | 38 | 110302 | 13 x 30 |
| StorageSd | SYMBOL_SD (CE) | 14 | 92962 | 20 x 30 |

The atlas now contains 20 masks and 99,358 coverage bytes. Generator `--check`
passes. All previous eighteen icon provenance records, including alpha hashes,
are unchanged. The entire application-ICO provenance record is unchanged, and
its SHA-256 remains `f1266e581bb4b831a75866571aa8cebe106c2686c0e4460a14e6ffdeaae43700`.
This is asset generation, not application compilation or hardware testing.
