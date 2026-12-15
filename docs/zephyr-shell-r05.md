# ZEPHYR R05 — shell and module folders

> **SUPERSEDED by ZEPHYR R07:** This Nyx-oriented shell design is historical
> and is not linked in current firmware. ZEPHYR is runtime-only; see
> [ZEPHYR runtime R07](zephyr-runtime-r07.md).

The historical R05 design superseded the flat R03 menu and described ZEPHYR as
a presentation host. Its right rail occupied one third of its content width,
with one entry per registered module. The left workspace started empty;
selecting a module opened its five top-level folders, and selecting a folder
opened its provider leaf list. The right rail stayed in place. Back returned
one level. Native registrations were Virtual Media, Connectivity, MEAPI,
ASMODEUS and System. Module count was independent of five folders; static
capacity was 16. The shell descriptor contract had no hardware actions or
capability logic. The prototype's native adapter retained the R04 capability
registry and existing routes. Only ISO/disk inspection used direct existing
native read-only tools; other qualified entries linked to native routes, with
missing controls disabled or empty. It added no physical access, runtime
providers or HOS changes.

This revision used static linked module descriptors, not a dynamic binary
plugin loader. Folder contents could contain multiple leaves, bounded at 32
per folder. Arbitrary deeper folder trees and OS renderers were left as future
extensions. Actual LVGL geometry/input required Nyx build and hardware
qualification. Regression covered registration, five-section validation,
navigation, a sixth module and the one-third-width formula.
