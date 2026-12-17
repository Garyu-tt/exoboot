# R20 independent review: WinUSB transport and MEAPI codec

Review date: 2026-12-17 (Europe/Kyiv user context).

Reviewer: `native_ui` agent. The transport and protocol implementation was authored by the separate `firmware_contracts` agent. This reviewer did not modify the reviewed backend implementation.

## Decision

**Acceptable for the first isolated preview build, subject to the complete R20 source gate.** No unresolved P1 or P2 implementation blocker was found in the reviewed transport and codec. This decision does not authorize console installation or claim the app has been tested on Windows or physical hardware.

This was a source review only. No compiler, CMake configuration, Windows executable, USB transaction, firmware installation or physical-console test was run by this reviewer. The outstanding R22 and R23 runtime checks remain necessary.

## Scope and evidence

Read in full:

- `include/companion/device.hpp` and `src/device.cpp`.
- `include/companion/protocol.hpp` and `src/protocol.cpp`.

Integration context included `src/main.cpp`, the service worker's connection, shutdown and error paths in `src/services.cpp`, and the UI snapshot/action boundary.

The firmware contract is pinned to [Garyu-tt/exoboot at fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781](https://github.com/Garyu-tt/exoboot/tree/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781). The sequence and authentication questions below were independently checked using read-only excerpts from the isolated server reference checkout, including:

- [exoboot/remote/meapi_mux.h](https://github.com/Garyu-tt/exoboot/blob/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781/exoboot/remote/meapi_mux.h).
- [exoboot/remote/meapi_link.h](https://github.com/Garyu-tt/exoboot/blob/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781/exoboot/remote/meapi_link.h).
- [bdk/usb/usb_gadget_exr.c](https://github.com/Garyu-tt/exoboot/blob/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781/bdk/usb/usb_gadget_exr.c).

The reference checkout and other projects were not modified. Source references establish what this pinned revision implements; they do not establish that the owner's device is running that revision.

## USB selection and session lifetime

Discovery uses the firmware's registered WinUSB interface GUID. Opening an arbitrary caller-supplied path is prevented by re-enumerating and matching it against an available interface. The code validates interface number, alternate setting, vendor class, protocol, endpoint count, bulk endpoint types, packet size and the expected IN/OUT pair before sending HELLO.

The file is opened with `FILE_FLAG_OVERLAPPED`. Each transfer owns a manual-reset completion event and a stack `OVERLAPPED`; the frame buffer remains alive until completion. Actual byte counts come from `WinUsb_GetOverlappedResult`, and a frame must contain exactly 536 bytes. A partial, oversized or malformed reply retires the session rather than being accepted as a complete command response.

External cancellation only sets an atomic flag and a cancellation event. It does not free a WinUSB handle while another thread uses it. The serial transport mutex protects the active session. On timeout or cancellation, the transfer requests `CancelIoEx` and drains its completion before releasing the event, frame or `OVERLAPPED`. This matches Microsoft's asynchronous-cancellation lifetime requirement: [CancelIoEx](https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-cancelioex), [WinUsb_ReadPipe](https://learn.microsoft.com/en-us/windows/win32/api/winusb/nf-winusb-winusb_readpipe), and [WinUsb_GetOverlappedResult](https://learn.microsoft.com/en-us/windows/win32/api/winusb/nf-winusb-winusb_getoverlappedresult).

The completion event is manual-reset, which avoids consuming an auto-reset signal in `WaitForMultipleObjects` and then waiting for that same completion again. Cancellation racing with normal completion is handled by checking the cancellation flag after collecting the transfer result.

The application service sets its stop flag, signals backend cancellation and joins the worker before destroying the device. It checks shutdown before and after connection work so a connection racing with teardown does not continue into its normal refresh sequence. The backend intentionally clears cancellation for a newly requested connection; its lifetime therefore still depends on the documented single-worker/service shutdown ordering.

**Limit:** transfer deadlines do not establish an absolute process-shutdown deadline. `CancelIoEx` is asynchronous, and a malfunctioning kernel driver can delay the completion drain. Releasing storage while an IRP is still pending would be incorrect. The reviewed implementation chooses storage safety; Windows unplug/cancel/driver-stall behavior remains a runtime acceptance item. The header's wording about bounded I/O was flagged to the backend author for clarification.

## Sequence handling, retries and authentication

The generation comes from `BCryptGenRandom`, must be nonzero and must differ from the immediately previous generation. A request's sequence is committed only after its payload, authentication tag and frame have been constructed. Allocation or cryptographic failure before commit cannot create an unsent sequence gap. Any transport or decode failure after commit closes the session. Sequence exhaustion also requires a new session rather than wrapping.

Two important firmware cases were checked directly:

| Firmware outcome | Observed pinned contract | Reviewed client behavior |
| --- | --- | --- |
| Management `DENIED` or `BAD_REQUEST` | Admission has already incremented the expected sequence before application dispatch produces the reply. | Retains the transport session and advances naturally to the next sequence; `DENIED` clears the authenticated flag. |
| Queue `FULL` | Queue admission returns before incrementing the expected sequence. Application-level `FULL` can also be produced after admission. | Closes the session for every `FULL` and does not replay the request, so neither case can cause a sequence mismatch or duplicate command through automatic retry. |

The firmware generates the challenge nonce only once for an active management generation. A failed authentication attempt does not itself reset that nonce; a generation change, key replacement or administrative drop does. The client's lazy challenge and reuse therefore match the inspected revision.

Privileged requests require an existing 32-byte key and use HMAC-SHA256 over the nonce, little-endian generation, little-endian sequence and command body. The tag length and maximum authenticated body agree with the typed interface. The BCrypt provider, hash handle and backing buffer have deterministic ownership. Stored key, nonce and intermediate keyed-hash object storage are wiped at their intended teardown points. Importing a key is distinct from successful device authentication.

No generic opcode console, raw request editor or speculative command ID is exposed by the app. Reconnection creates a new session; it does not replay a firmware write.

## Frame and A/B validation

The codec writes fixed-size zero-initialized EMH1/EMX1 frames with management channel zero. The decoder requires the correct EMR1 magic, generation, channel and sequence, the exact slot size, an allowed payload length, zero padding, CRC32 integrity and a known status. Error payloads cannot silently carry a fabricated extension. Little-endian reads reject truncated words before accessing them.

The A/B decoder requires the pinned version-1 96-byte envelope. It checks journal sequence, slot and record indices, trial/confirmed relationships, retry bounds, integrity masks and agreement between valid-image bits and SHA-256 evidence. Unknown layouts are rejected rather than guessed. An image hash is integrity evidence, not a publisher-signature or hardware-compatibility guarantee.

The staged-image inspection method is read-only: it checks that the console runs its confirmed slot with no pending trial, verifies the supplied digest already exists in the inactive slot, sends the official preflight operation, validates its receipt and compares A/B state before and after inspection. It contains no stage, activate, reboot or payload-install operation.

The public production installation and autonomous 60-second rollback capability constants remain false. Watchdog observations are exposed as actual counters/register evidence, not mislabeled as proof of an autonomous recovery timer. The absence of the required firmware recovery contract remains a release dependency; no host-side countdown is substituted for console recovery.

## Integration observations

- USB operations are confined to the application's serial worker; UI callbacks enqueue work and obtain synchronized state copies.
- The service checks `device_.connected()` when handling failures, including `FULL`, so it can clear a session the backend has deliberately retired.
- Connecting a different device or losing authentication clears the relevant previous observations. The UI does not retain an old console's A/B state as if it belonged to a new session.
- INFO's implementation revision is not assigned to the UI's firmware-version field.
- Measured latency covers the PING and STATUS pair. The diagnostics graph is labeled `PING + STATUS` to preserve that meaning.

## Required subsequent evidence

After the complete R20 review gate is closed, R21 must establish actual MinGW/Windows ABI and link compatibility and execute the authored offline tests. R22 must cover window shutdown during pending I/O, hot unplug, cancellation, reconnect, imported-key failure and recovery, malformed or short replies, and service/UI state after a retired session. R23 requires an authorized physical console and read-only contract verification before any separate installation qualification is considered.

No physical-hardware behavior or 60-second recovery result is claimed by this review. **The decision is source approval for an isolated preview build, not production-release or flashing approval.**
