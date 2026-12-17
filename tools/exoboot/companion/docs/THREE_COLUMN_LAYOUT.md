# Three-column Companion layout

Owner direction, 2026-12-17, reconciled with the later common-interface brief.
The canonical source is shared/exo_ui/catalog.c. The three columns remain
visible together; navigation does not replace them with nested shell instances.

## Information structure

| Left main section | Middle pages | Contextual quick setting | Middle interactive entries |
|---|---|---|---:|
| Home / Главная | Existing dashboard | None | At most 5 |
| Boot / Загрузка | Boot Manager, Virtual Platform | None | At most 5 |
| Device / Устройство | Hardware, Storage, Diagnostics, Power | None | At most 5 |
| Connections / Подключения | Connectivity, Remote Management | Guest mode | At most 5 including switch |
| Settings / Настройки | System, Security, Maintenance, About | Console-theme sync | At most 5 including switch |

There are exactly five main section controls. Their large source icons and labels
occupy equal-height slots through the available left rail. The center column
provides the selected folder's pages and its relevant quick setting. The right
column provides the selected page's data, explanations, forms and actions.

The five-entry limit includes quick switches. Longer folder contents are paged
inside the middle column, without adding roots. Back is in the top status strip.
The twelve service-facing page IDs remain stable; generic parameter, theme and
Zephyr presenters extend that binding. Focus movement never sends a mutation.

## Visual direction

Use the genuine Exoboot/Nyx icon masks and Exoboot Obsidian color roles. Add
depth through gradients between those roles, restrained separators, hierarchical
lists and original device artwork. There is no card-grid navigation. The double-chevron
geometry remains unchanged. Charge and SD-card symbols come from the actual
upstream symbol table; a USB symbol does not stand in for battery charge.

Light appearance remains a Companion adaptation. Decorative artwork contains no
invented battery level, temperature, storage measurement, successful operation
or connection indication. Empty live fields remain explicitly unknown. The
console-theme setting requires a negotiated owner snapshot through the new shared
interface; sharing Obsidian colors is not evidence that a snapshot was received.

## Interaction and sizing

- Ctrl+1 through Ctrl+5 select main sections. F6 / Shift+F6 move among the left,
  middle and functional regions. Native controls retain names, focus and their
  normal Invoke/Toggle behavior. Arrow focus does not trigger a device action.
- Contextual switches remain fixed in the middle column. Scrolling page content
  only changes the right column. Focus on a right-column control below the current
  viewport must reveal that control without moving either navigation column.
- Compact sizes preserve all three columns. Forms reflow their action rows and
  use the right content scrollbar. At a small work area or high DPI, explanatory
  decoration yields space before a required navigation item or switch disappears.
- WebView bounds, headings, forms, progress, footer and notifications share the
  right column's content origin. DIP-to-pixel conversion occurs at native-window
  boundaries.
- Windows high contrast uses system colors with a solid fallback. Reduced-motion
  settings take precedence over decorative animation. D2D resources are released
  on target/theme changes.

## Acceptance boundary

The previous build 06 provides functional baseline evidence for the unchanged
services. The new layout still requires its own source review, gated Linux build
and Windows rendering/navigation check. A source specification, static assertion
or old screenshot alone does not qualify the new three-column executable.
