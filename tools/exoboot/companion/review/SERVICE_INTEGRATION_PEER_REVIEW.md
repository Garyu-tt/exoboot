# Independent service and transport integration review

Date: 2026-12-17. Reviewer: `native_ui`; implementation owner: root. Source-only review of the main integration tree. No compiler, EXE, gateway process, USB operation or physical-console update was started by this reviewer.

## Reviewed source identity

| File | SHA-256 |
| --- | --- |
| `src/services.cpp` | `3bc5c61dcbdffb98b2d5007121e688fbedfa71c55df220edec6eea01f649727f` |
| `src/gateway.cpp` | `4bcf9d486a478e5b762133980263a6112ea16fec756d4b12894e49cda3aabe1e` |
| `src/device.cpp` | `be5cf0f0b8a27aa04690b8a1b43b3290fad3a8f22ad9c8869c8b3071498e9f80` |
| `include/companion/services.hpp` | `156049cda7eb4210c97737888df628f729a9e4c90463473a38c6111f2576ae44` |
| `include/companion/gateway.hpp` | `a6d10b15775940c670e1b0d99cba618cb155c589887b0e411b1b03626f450c60` |
| `include/companion/device.hpp` | `4e440eea6ff8d0f9f74e6a17704067612fe14ef33f4a85d0d741a07ce88d1e00` |
| `src/protocol.cpp` | `9faa0dccfe1f56b6d6848512e6d0bac2beeae263c5fd5c254250733a07028ad5` |
| `src/telemetry.cpp` | `e3f5c07d8aa991a0df60d6bf24165f2d1dbd6b5be59775a09b0f91a0163c5fb4` |
| `include/companion/telemetry.hpp` | `6e7fafd204960d34a322890c564e010407db6025153da4efc945d725efb099c1` |

The shared theme/wire semantics were read as dependencies: `theme.c` SHA-256 `888e135488c8d43572fd31d299337c8ff25eb13af9e5bfc78bcc15dfcc47deb1`, `wire.c` SHA-256 `dd2195124ecc2e9c3cb1049630a7685824b9b69d208ee8cfece6ab49cdee92c6`. The current isolated Exoboot gateway's `tools/exoboot/meapi_http.py` and `meapi_interface.py` were read to check the HTTP outcome contract; their separate implementation review remains with their owner.

## Findings and corrections

### SERVICE-INT-01 — removal after a submitted write was not classified as indeterminate

The initial `DeviceClient::Impl::interface_exchange` catch listed transport/timeout/protocol/session/cancellation errors but omitted `unavailable`. `native_error()` uses `unavailable` for device-removal errors. Such an error can arise while reading the response to a mutation that already reached USB. The exchange closed the transport, but the service did not receive `indeterminate` and therefore did not suspend automatic reconnect.

Root corrected `request()` to expose a submission flag. It starts false, is not passed to the preliminary authentication challenge, and becomes true immediately before the mutation's frame exchange. After that point, any unclassified failure becomes `indeterminate`, including device-removal/unavailable. Complete link DENIED, BAD_REQUEST and FULL receipts retain their known rejection handling. Preparation, allocation and BCrypt failures before submission are not reported as console writes. The generic exception path follows the same submission boundary.

The corrected source was reread. This finding is closed in the source identity above; no disconnect experiment was performed.

### SERVICE-INT-02 — a valid event was not necessarily the submitted operation's receipt

`exui_theme_accept_event()` intentionally accepts valid events from any permitted editor. Calling it alone on a mutation response did not establish that the event acknowledged this particular request. A syntactically valid next-revision event with a different origin/request could otherwise increase `theme_write_receipt` and cause the UI to consume the wrong draft.

Root now checks origin, request ID, transaction, operation, owner epoch and the exact next revision before accepting the event. A preview cannot change fields outside the submitted mask; every requested value must match the event delta or the prior observed value for a no-op. A contradictory response or invalid owner transition is `indeterminate`, not a successful receipt or an automatic replay. The receipt counter advances only after the accepted projection is published.

The corrected source was reread. This finding is closed in the source identity above; no fabricated success/conflict test result is claimed.

## Other boundaries examined

- Manual update consent is transient and tied to the validated immutable archive hash and host session. Selecting/revalidating an archive, changing authorization or retiring the connection clears consent. An install request captures the archive identity and host epoch at enqueue time and rechecks them before proceeding. Consent is consumed before the transaction; a checked box never schedules installation by itself.
- The install gate requires a direct, authenticated owner USB session, a Native-compatible Nyx image and an A/B observation accepted by `ab_update_ready()`. Safe images may pass ZIP integrity checks but cannot pass the Native installer gate. The immutable image is copied and SHA-256 checked again inside the transaction.
- Before BEGIN, the device rereads A/B and compares the full approved observation. Sequence space reserves the whole transaction. Chunk receipts, FINISH, staged inactive-image digest, preservation of the confirmed image, preflight state and final activation transition are checked. No request is automatically resent; no reboot is sent. After a mutation without verified completion, the session is retired and the service requires an explicit reconnect and a new decision.
- ZIP validation catches only package validation failures. A later USB refresh failure does not mislabel a valid ZIP as corrupt.
- Theme and scalar writes carry the owner epoch/revision displayed by the editor, plus the queued host epoch. They do not silently substitute the latest version. Foreign conflicts refresh observations without replaying the edit. The UI consumes only the corresponding own-write receipt; a same-value accepted parameter write need not advance the parameter revision.
- Scalar reads validate the shared descriptor and publish only into the still-current host session. Remote changes pass the shared access/validation rules, including native-confirmation restrictions. A parameter's availability and read status remain distinct from the accepted-write receipt; the receipt is not a claim that no later editor could change the value.
- Gateway connection retires direct USB before using the existing loopback broker. The client opens only the validated `http://127.0.0.1:<port>` management origin, disables redirects/HTTP authentication/cookies, limits response size and read deadlines, and never starts or replaces the existing gateway. The broker's explicit `unknown`/`not-sent` error header is used; unverified submitted mutation replies are not retried.
- A vanished negotiated theme provider clears the synchronized projection and watched parameter instead of continuing to display an old theme as current. Unconnected, offline and Guest sessions cannot acquire a console-theme projection from a local palette.
- Telemetry uses the authenticated existing `0x21c` v1 contract, with schema/count/length/metric identity/state/sentinel checks. Device time subtraction determines freshness; zero and negative real measurements remain valid. The UI receives actual samples only. Battery percentage and a firmware version are not invented from unrelated fields.
- The serial worker owns mutable transport/replica state. UI wakeups use a posted message and do not expose worker I/O to the UI thread. Shutdown and access-mode transitions signal cancellation; pending native USB I/O is drained before its buffers and handles are released.

## Result and limits

No additional source blocker was identified in this scoped review after the two corrections. `git diff --check` passed. This is not approval evidence for hardware behavior, installed firmware capability, a qualified 60-second rollback, WinHTTP runtime behavior or a complete integration build. Server compilation follows the fresh aggregate R20 gate; new Windows and physical-device acceptance are separate, and development must not flash a console automatically.
