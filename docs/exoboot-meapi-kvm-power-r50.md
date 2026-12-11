# R50 - KVM power panel and browser backlog

Host-only changes. Three explicit confirmation controls use existing authenticated reload, restart and power-off operations. Availability is checked on connection, periodically, and immediately before submission. Pending actions expire after five seconds; input is cleared before execution; duplicate requests are refused while pending. After an ACK the worker stops, and the UI distinguishes accepted from physically completed. Ambiguous command failures are never automatically replayed. No automatic reconnect or power-on from fully off.

Added operator-requested HTML/browser gateway to docs/exoboot-r24-roadmap.md. The future gateway should own USB exclusively and share a bounded session with desktop and browser clients. Default loopback, authenticated remote access by explicit opt-in, no raw command endpoint. Browser service is planned, not implemented.

Validation: 43 Python MEAPI tests (eight new power tests), 20 route tests, git diff check. No GUI or physical hardware acceptance; no firmware change or new build. Native firmware stays R48; Safe branch stays R44. Existing R37 activation issue remains unresolved.
