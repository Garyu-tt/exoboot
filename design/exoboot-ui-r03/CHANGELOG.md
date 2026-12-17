# R03 changelog

## 2026-12-17

### Changed

- Bound Connect list height to the visible body, preserving native list scrolling.
- Anchor Connect's keyboard notification-area menu to its own icon rectangle, with the existing cursor fallback.
- Reveal the active, eligible Companion inspector control after resize/DPI layout without changing route or activating an action.
- Project negotiated console theme colors and motion onto existing Web semantic properties; update telemetry trace/fill while preserving unavailable-sample gaps.

### Added

- Optional host-side EXUI negotiation and a bounded single-worker delivery broker, reusing the existing MEAPI Client and wire contract.
- Explicit Web states for local, offline, unsupported, reading, unavailable, preview, synchronized and synthetic-owner rendering; RU/EN status and a local follow preference.
- Scoped sequence/lifecycle/broker regressions and read-only browser codec/lifecycle coverage.

### Fixed during review

- Treat only consumed BAD_REQUEST/DENIED as optional capability absence. FULL/unknown rejects retire the Client; they are never replayed or followed with a mismatched sequence.
- Do not reapply an old theme on an OS contrast/motion event while a fresh owner snapshot is required.

### Unchanged dependencies

The owner-side firmware extension and production OS overlay service are independently reviewed components. This host/presentation change does not enable them by assumption.
