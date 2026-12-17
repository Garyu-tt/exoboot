# Connect R02 — explicit limits

This is a native **presentation/observer implementation**. The initial reviewed
revision has a server build; the current source must match its own R20/build
record before Windows runtime qualification. It is not a claim that #269's
entire workflow has passed on hardware.

| Requirement | Current implementation | Remaining qualification/dependency |
|---|---|---|
| USB plug-and-play awareness | SetupAPI present-interface metadata plus class-scoped device notifications | Actual Windows hotplug/driver qualification; metadata alone cannot prove signed device identity |
| Existing Web/IPMI | Strict bounded GET status; explicit fresh-epoch loopback browser opening | An existing separately prepared gateway is required; no automatic gateway installation/startup |
| Ready | Real-source current gateway reports online after its existing signed INFO flow | HTTP status is not an independent cryptographic attestation; no additional authentication protocol invented |
| Pairing/trust | Honest dependency/help; no key reads | On-console confirmation, trusted-PC/token/revocation interfaces absent in inspected production contract |
| Native notifications | `Shell_NotifyIcon` `NIF_INFO` system fallback, click-to-restore and opt-out | Separate actionable WinRT Toast buttons and a registered desktop activation identity not implemented; fallback is labelled in Settings. Notification clicks cannot carry an epoch, so they restore Connect without automatically opening Web. |
| Singleton | Per-user, per-Windows-logon-session mutex and restore message | Cross-logon-session service ownership is not introduced; existing gateway still owns USB |
| Flyout | Same live status panel anchored near the tray inside its monitor work area; dismisses on external activation and restores normal bounds/page separately | No second window/observer state; actual shell placement and multi-monitor DPI qualification pending; disabled in offline QA together with tray registration |
| Auth failure | HTTP refusal/unsupported result is explicit; no hidden key or owner-mode transition | Existing status payload has no typed pairing/auth-phase field; worker explanation stays text |
| Reconnect | Observes gateway loss and subsequent epochs; never replays commands | Gateway owns its retry/backoff and USB release; Connect does not restart or terminate it |
| Multiple interfaces | Shows the discovered list; no arbitrary first-device selection | Existing gateway must choose/authorize its session; status API has no device identity correlation field |
| Guest | Status only; opening controlling Web and startup changes prohibited | Guest does not make an already running gateway read-only or revoke its owner key |
| Notifications history | At most 100 local, in-process transitions | No cross-process notification database/ack service; history does not survive process exit |
| Packaging | One native EXE; static C++ support; transparent icon resource | Installer, signed publisher identity and uninstall UX are not supplied in this increment; startup toggle edits only its own value |
| Graphics | Shared canonical vector painter/tokens; target-size icons, native checkbox toggles and custom-painted closed/popup ComboBox rows | Physical Windows display/DPI/contrast/accessibility and shell-notification acceptance pending; high-contrast native fallback is deliberate |
| Short work area | Native body controls are clipped to a scrollable viewport; text/actions reflow and focused controls are revealed | High-DPI/short-monitor pointer, keyboard and popup behavior still needs actual Windows evidence; no unobserved scale is qualified |
| Console operations | None: no USB handles, MEAPI writes, update, pairing, power or restart | Physical operations are outside this design implementation and were not performed |

The source includes a native fallback instead of an imitation Toast drawn inside the app. Adding actionable WinRT Toast later needs a reviewed installed desktop identity/activation path and Windows qualification. It must preserve the same fresh-request/epoch validation and must not create Start Menu registrations silently during an offline UI run.
