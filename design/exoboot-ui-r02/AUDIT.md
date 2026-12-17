# Audited starting points and ownership

## Existing work reused

| Input | Pinned identity | How it is used |
| --- | --- | --- |
| R01 graphics and HANDOFF | Exoboot PR274, `cf9ff9b9ada756b3314d289116637a037e3af9f6` | Original double-chevron marks, icons, source resources and handoff retained in `design/exoboot-vector-r01` |
| Public Exoboot/Nyx interface | PR244, `46b741f4f51efd6525c22e1aa53caa2538a34815` | Five-root and twelve legacy-route inventory, existing LVGL event/launch/input/Inspector and telemetry paths |
| Companion | Existing source `5e69f44d02e742575fa38de7d4878378ffc06959` | Existing C++20 Win32 application, services, transports, settings, update parser, owner theme/registry adapters and WebView2 |
| Exodus | EXODUSx1 `eb12bbad256535212c3a5b8760a8f7698a9d80b5` | Existing shell/launcher IDs, guarded launch and control-center callbacks |
| Exodus UI donor | CorkDeck `adc0b52284e9e57d18808427a770a2a162c76bf0` | Existing SDL UI implementation adapted rather than replaced |
| Skrillex | `eb5cd79e192554eef3b8a71f49257730c673d2d2` | Read-only audit of existing integration; no low-level change |

The R01 directory is copied byte-for-byte from its original tree. New assets
are separate. The canonical generator normalizes graphics for renderers without
silently redrawing or replacing the original logo. The Windows shell ICO files
contain multiple sizes derived from their transparent vector sources.

## Current task and dependency review

Exoboot issues 221/239 define Web parity and semantic input requirements. Issue
267 and the latest owner direction require the four-section Zephyr drawer;
older recursive interface proposals are superseded. Issue 269 and the existing
gateway code define the Connect boundary. Issue 273 proposes pairing/revocation;
that proposal is not treated as an already implemented endpoint.

The public PR244 head was checked again before publication and remained `46b741f`.
Its work is preserved as the base of a separate visual branch. No concurrent
Codex branch, hardware backend or private firmware snapshot is overwritten.

## Duplicate presentations consolidated

- Independent raster/icon draw paths now consume a canonical SVG geometry stream.
- Generic route descriptions and the explicitly different Companion descriptions
  come from a common presentation model; original route IDs remain stable.
- Semantic palette roles generate C/CSS data. Each renderer adapts presentation
  capabilities; neither palette selection nor a mock connection creates owner
  authorization or a hardware state value.
- The Zephyr view groups existing module/function definitions into four sections.
  It does not create four new state owners. Recursive aliases are filtered at
  the presentation boundary, and closing restores the existing context.
- Web continues using its single gateway, cache, WebSocket and input-credit flow.
  Connect observes Windows metadata and the existing local status endpoint; it
  does not become a second USB transport owner.

IRIS, ASMODEUS and Memory Fabric have owner-aware representations and explicit
unavailable states. A visible item is not an implementation of a missing module
control API. The detailed distinctions are in [PARITY.md](PARITY.md).

## Isolation

Sources are saved in separate worktrees/branches. Server work uses a new private
project under `/srv/mirbi/memory/projects`; the read-only root filesystem was not
remounted. Dependencies were reused or extracted into private directories.
Compilers and SDKs were not installed on the owner's Windows machine. No
physical-console update, reboot, authentication or setting mutation was performed.
