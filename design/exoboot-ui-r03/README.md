# Exoboot visual R03 — desktop resilience and shared Web theme

This increment continues the reviewed R02 tree `f02bb8a61d99320a084a8dba1ee5c11a489d2be9` published by PR277. The existing R01/R02 vectors, semantic tokens, five-root three-column shell, Home branding and four-section Zephyr drawer remain the visual source. No replacement design language or firmware owner is introduced.

## Implemented scope

- Connect keeps its native device/history lists within the actual viewport and anchors a keyboard tray menu to its notification icon.
- Companion reveals an eligible focused inspector control after resize/DPI relayout through its existing scrolling helper.
- The existing KVM worker negotiates the already-defined optional shared interface using its existing authenticated Client. A bounded broker delivers interface requests on that one worker; HTTP never opens another USB session.
- Web follows the negotiated theme snapshot and versioned deltas. It changes supported semantic colors, graph colors, animation duration and color scheme in place, retaining KVM and navigation objects.
- The user can turn theme follow off or select local appearance. Only that local preference is saved in the browser. A later opt-in reads current owner state; saved console colors are never overwritten by browser state.

## Ownership and availability

The existing Theme Editor and owner retain persistence, preview, cancellation and conflict handling. The Web renderer exposes only PROBE, SNAPSHOT and EVENTS. The existing native Companion uses its own negotiated owner protocol for editing. The host endpoint accepts only the already-defined EXUI commands and is guarded by exact loopback authority/origin, binary framing, epoch and queue limits.

The R02 public firmware branch does not dispatch MA_INTERFACE. This host-only increment deliberately does not import the donor firmware dispatcher or alter low-level code. Unsupported BAD_REQUEST/DENIED negotiation leaves KVM available and shows a clear unavailable theme state. A pre-admission FULL/unknown rejection retires the Client instead of advancing a mismatched signed sequence. Hardware theme synchronization requires the independently reviewed firmware extension to be present; its presence on a physical console was not checked here.

The Web renderer does not infer font or icon resources, wallpaper IDs, density, spacing or geometry from colors. OS forced colors and reduced motion take precedence. No physical latency claim follows from synthetic browser measurements.

See [PROGRESS.md](PROGRESS.md), [ROADMAP.md](ROADMAP.md), [CHANGELOG.md](CHANGELOG.md) and the adjacent review evidence. R02 receipts remain historical evidence for their exact inputs.
