# Firmware contracts and implementation boundary — 0.2.0

## Source provenance and installed-device status

Repository: [Garyu-tt/exoboot](https://github.com/Garyu-tt/exoboot).
The current integration uses these exact source revisions:

| Revision | Role |
|---|---|
| `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781` | Historical master reference used for the first Companion implementation. Earlier “no telemetry/no theme API” findings were scoped to that tree. |
| `46b741f4f51efd6525c22e1aa53caa2538a34815` | Current five-root UI branch, including the later telemetry and Zephyr R07/R08 contracts. |
| `b5d8e78b9165b5c0f2d339a3a222ab21d375ded6` | Parallel ASMODEUS/Zephyr R09 reconciliation source. |
| `575b521debadb94074cf71643db8207a4ccdf3e0` | Isolated local merge of both branches, retaining both parents and removing the competing legacy Zephyr window/hotkey block. |
| Additional shared-interface source patch | The new C registry/router/theme owner and `MA_INTERFACE=0x21e` integration. It is additional work on the merge, not a command already present in the unmodified base. |

The merge checkout is isolated from parallel Exoboot/Skrillex projects. Its local
commit is not presented as a published upstream release. The source patch and
Companion must pass their own review/build/runtime gates before release.

The owner reports that the required version has been flashed. The exact installed
commit has not been supplied, and physical acceptance in this task is **NOT_RUN**.
Use negotiated capabilities in the active session; do not infer the installed
extension from a local source string, INFO implementation revision or that report.

The upstream host reference is Python plus C firmware headers, not an existing
C++ desktop library. Companion ports the established wire contract to C++20/
WinUSB and reuses the common C interface code. The Windows application does not
require Python. Adapted protocol and shared-core source is `GPL-2.0-only`.

### Primary source map

| Source path | Contract |
|---|---|
| `tools/exoboot/meapi_usb.py`, `meapi_screen.py`, `usb_snapshot.py` | Fixed USB slots, HELLO, reply validation and endpoint selection |
| `tools/exoboot/meapi_admin.py` | Existing HMAC client, native update commands and A/B checks |
| `tools/exoboot/meapi_telemetry.py` | Existing versioned telemetry decoder and negotiation |
| `exoboot/remote/meapi_mux.h`, `meapi_link.h` | Frame admission, sequence rules, lane dispatch and the new extension whitelist |
| `exoboot/remote/meapi_admin.h` | Existing admin operations and the newly added `MA_INTERFACE` constant |
| `exoboot/remote/usb_descriptor.h`, `usb_winusb.h` | Owner-provisioned identity, endpoints and WinUSB GUID |
| `bdk/usb/usb_gadget_exr.c` | HMAC validation, native handlers, upload lifecycle, telemetry and new interface callback |
| `exoboot/core/nyx_ab.h`, `nyx_ab_watchdog.h`, `profile_paths.h` | Native A/B journal, optional watchdog contract and image profiles |
| `nyx/nyx_gui/frontend/widgets/telemetry_{registry,wire,engine}.h` | Actual telemetry IDs, states, units, history and freshness |
| Companion `shared/exo_ui/{core,catalog,setup_catalog,theme,wire}` | Canonical new shared registry, routing, owner/replica and wire source |
| Firmware patch `exoboot/interface/*`, `nyx/nyx_gui/interface_owner.*` | Shared-source mirror and the one Nyx owner binding |
| `tools/exoboot/meapi_interface.py`, `meapi_http.py`, `meapi_kvm.py` | New bounded broker on the existing authenticated gateway worker |

The existing [USB dispatcher in the five-root parent](https://github.com/Garyu-tt/exoboot/blob/46b741f4f51efd6525c22e1aa53caa2538a34815/bdk/usb/usb_gadget_exr.c)
and [native A/B state machine](https://github.com/Garyu-tt/exoboot/blob/46b741f4f51efd6525c22e1aa53caa2538a34815/exoboot/core/nyx_ab.h)
provide upstream provenance. New patch files must be read from the delivered
source; those links do not claim the extension already exists in the parent.

## USB session and framing

Discovery uses the dedicated WinUSB interface GUID
`{2f04eaa7-451b-4e50-98a3-862b6f7b7b9d}`. The selected present path must expose
interface 0, alternate 0, class `0xff`, subclass 0, protocol 1 and exactly two
bulk endpoints: OUT `0x01`, IN `0x81`, with 64/512-byte packet sizes for the
supported USB speeds. VID/PID are owner-provisioned; the R36 example
`1209:0001` is not a universal allocated identity. Companion neither scans
unrelated USB functions nor installs/provisions a driver or device identity.

`CreateFileW` opens the selected interface with share mode zero. One serialized
worker owns the WinUSB session. A running IPMI gateway must be the sole USB owner
when its KVM worker is in use; Companion then uses the gateway broker or requires
an explicit release before direct USB. It does not terminate a competing process.

Every transfer is a **536-byte** slot: a 24-byte header, up to 512 payload bytes,
and zero padding. All integers below are little endian.

| Offset | Type | Meaning |
|---|---|---|
| 0 | LE32 | HELLO `0x31484d45`, REQUEST `0x31584d45`, REPLY `0x31524d45` |
| 4 | LE32 | Lane; typed Companion management operations use lane 0 |
| 8 | LE32 | Nonzero session generation |
| 12 | LE32 | HELLO sequence 0; ordinary requests 1..`0xfffffffe` |
| 16 | LE32 | Payload length |
| 20 | LE32 | IEEE CRC32 over header bytes 0..19 followed by payload |
| 24 | Bytes | Payload and mandatory zero padding |

A fresh BCrypt random generation is used on each connection; the immediately
previous generation is not reused. Generation identifies a session, not an
owner. HELLO succeeds with status 0, A=512, B=4 and no extra bytes. Other receipts
carry status/A/B and up to 500 extra bytes. Statuses are OK=0, FULL=1, DENIED=2
and BAD_REQUEST=3; non-OK receipts have exactly the three-word payload.

Magic, lane, generation, sequence, length, padding, CRC and status are validated.
Admission-level MUX_FULL does not consume a sequence, while an application FULL
can follow consumed admission. Companion retires the session on either case.
DENIED/BAD_REQUEST consume an admitted sequence. Transfer errors, malformed replies,
timeouts and cancellation also retire the session; no request is replayed.
Reconnect may establish a fresh session but does not repeat the failed mutation.

Native transfer deadlines are 5 seconds for write and 15 seconds for read,
matching the reference client. Cancellation drains the pending IRP before its
buffers/OVERLAPPED are released. A faulty driver can delay completion; this is
not a hard shutdown-time guarantee. Reserved files/HID/guest lanes do not imply
a general production file or peripheral service.

## Existing owner authentication

The owner key must already exist as the firmware's 32-byte
`exoboot/meapi-admin.key`. Companion imports an existing key and optionally stores
its local copy with DPAPI. It does not enroll a console or create a trusted-PC
registry. Guest mode skips owner-key loading, import and removal, allows explicit
public PING/STATUS sessions, does not remember guest device selection and does not
automatically reconnect. Guest/offline/transition states gate privileged actions.

`MA_CHALLENGE=0x200` returns A=1, B=480 and 32 nonce bytes. The existing dispatcher
keeps one nonce per generation; a failed MAC does not rotate it. Privileged bodies
contain 4..480 bytes, followed by a 32-byte MAC:

```
body || HMAC-SHA256(key,
                   nonce || LE32(generation) || LE32(sequence) || body)
```

The typed client uses BCrypt, wipes key/nonce storage at the relevant lifecycle
boundaries and never logs secrets. `authenticated()` means a signed request was
accepted in this session. USB traffic is not encrypted and upstream replies have
CRC-only integrity, not a reply MAC or cryptographic device identity. Per-PC
credential issuance/revocation and one-time pairing tokens remain unimplemented.

## Typed observations and new negotiated operations

There is no arbitrary-opcode console or general shell/memory/file dispatcher in
the public DeviceClient API.

| Method / operation | Opcode | Actual meaning |
|---|---|---|
| `ping()` | `1` | Protocol 1 and opaque PING word 3; not a capabilities bitmap |
| `status()` | `2` | Chip ID and SD-mounted boolean |
| `info()` | `0x208`, signed | Implementation revision, UI route, pointer count and power-allowed observation |
| `ab_status()` | `0x20f`, signed | Strict v1 96-byte A/B evidence |
| `watchdog_status()` / `watchdog_evidence()` | `0x210`, signed | Poll counters/timing or raw Timer9/WDT4 observations; not a recovery qualification |
| `telemetry_snapshot()` | `0x21c`, signed | Existing nine-metric v1 snapshot, 156 extra bytes |
| `inspect_staged_update()` | A/B, `0x20b`, A/B | Inspect an already staged candidate without staging or activation |
| Interface PROBE/SNAPSHOT/EVENTS/MUTATE | New `0x21e`, signed | Negotiation, shared theme observation and explicit versioned owner edits |
| Interface FEATURE_READ/FEATURE_CHANGE | New `0x21e`, signed | Typed registered-parameter access delegated to the real provider |
| `install_manual_risk()` | Existing `0x202/203/204/20b/205`, signed | Explicit Native inactive-slot update described below |

INFO still reports implementation revision 48 in the inspected dispatcher. It is
not firmware semver, build identity or a theme ID. The source package's commit
metadata also does not establish the currently running image's commit.

### Real telemetry v1

The later branch genuinely implements `MA_TELEMETRY_SNAPSHOT=0x21c` and
`MA_TELEMETRY_HISTORY=0x21d`; their absence in historical `fbf9cde…` is not a
current limitation. Companion intentionally maps snapshot **v1 only**:

| ID | Measurement | Raw unit |
|---|---|---|
| 0 | SoC temperature | 0.01 °C |
| 1 | Battery voltage | mV |
| 2 | Battery current | µA, signed |
| 3 | Battery net power | mW, signed |
| 4 | Last UI work | µs |
| 5 | PCB temperature | °C |
| 6 / 7 / 8 | CPU / system / EMC clock | kHz |

The reply is `version,count,device_ms`, then nine ordered rows of
`id,at_ms,value,state`, all LE32. States distinguish unobserved, valid, failed and
stale. `INT32_MIN` is the missing sentinel; valid zero/negative measurements must
not be discarded. The port checks exact length, order, states, sentinel use and
age semantics. Direct-owner telemetry feeds the Dashboard/diagnostics source
path; it is not enabled in Guest/offline mode.

Battery percentage is absent. Battery net power is not total-system consumption.
Upstream v2/v3/v4 and history contain more observations, but this Companion v1 port
does not claim their storage/fan/history/UI mappings. See
[TELEMETRY_CONTRACT.md](TELEMETRY_CONTRACT.md) for full bounds and freshness rules.

### Shared interface extension

The new patch reserves `MA_INTERFACE=0x21e`, adds it to management-lane dispatch
and invokes its callback only after the existing HMAC and session validation.
The shared envelope has ABI 1 and bounded commands: 1 PROBE, 2 SNAPSHOT,
3 EVENTS, 4 MUTATE, 5 FEATURE_READ, 6 FEATURE_CHANGE. Its maximum body/reply is
480 bytes. PROBE returns theme schema, field count, registry ABI, capability bits
and the supported-field mask. A successful negotiation in the exact session is
required before any other typed interface request.

The registry owns IDs, metadata, access rules and provider bindings. The router
owns canonical views and transient navigation; Exoboot has five roots and Zephyr
has a separate five-root composition with a single Exoboot alias. Native modules
can project existing descriptors, but the protocol does not enumerate a dynamic
remote module catalog. Visible routes, an OS-related label or a capability
observation never substitute for an actual OS provider or permission.

Theme schema 1 has 30 fields. The console is the serialized owner; Companion and
web views hold validated session-bound replicas. Preview, Save, Cancel and Restore
use expected epoch/revision, editor origin, request ID and transaction. Events are
bounded, ordered and resynchronized from a snapshot after gaps. A 30-second
editor lease cancels abandoned preview state without a storage write. Renderer
support is explicit; schema membership does not promise every effect everywhere.
See [CONSOLE_THEME_CONTRACT.md](CONSOLE_THEME_CONTRACT.md).

Old firmware without the new extension returns Unsupported. It remains usable
for whichever existing observations it actually supports. No theme capability
is inferred from HELLO, INFO, pixels or compile-time Obsidian colors.

## Manual Native A/B update

This path is carried forward from the completed 0.1.1 manual-update work. It is
source-integrated here; the changed 0.2.0 tree needs its own acceptance. Explicit
risk consent waives only the unqualified automatic recovery guarantee, not the
native state, authorization, image or integrity checks.

The service retains the verified archive/image and binds an initially unchecked,
nonpersistent acknowledgement to its archive SHA-256 and nonzero host session.
Install is a separate action and consumes that consent. It requires direct USB,
a current authenticated owner, a Native image, no Guest/offline/gateway mode and
an exact approved A/B observation. Queued requests also carry session and archive
identity so a stale UI click cannot install a replacement candidate.

| Step | Existing firmware request and proof |
|---|---|
| Validate | 160 bytes..2 MiB; `GCTC` at `0x98`; Native profile byte `0x4e` or legacy 0 at `0x9f`; immutable bytes must match SHA-256 |
| Before state | Valid v1 A/B journal; running equals confirmed; no pending trial; confirmed image/hash evidence valid; journal and transport sequence headroom |
| BEGIN | `0x202,size`; success A=472, B=size |
| DATA | `0x203,offset,bytes`, at most 472 image bytes; success A=next offset, B=size |
| FINISH | `0x204,SHA256`; success A=size, B=0; native code writes/syncs/verifies the inactive image |
| Staging readback | Same journal/confirmed/running state, confirmed image unchanged, target hash equals the approved image |
| PREFLIGHT | `0x20b,SHA256`; success A=0, B=inactive slot; another A/B read must still equal the staged observation |
| ACTIVATE | `0x205,SHA256`; success A=0, B=inactive slot; arms the native trial journal |
| Final readback | Sequence advances once, confirmed/running and good-slot evidence are preserved, trial is the target with two attempts, journal record changes as expected and target hash matches |

A/B status is eight LE32 words—sequence, confirmed, trial, attempts, running,
valid-image mask, journal-match mask and record index—followed by SHA-256 A and B.
Slots 0/1 mean A/B; 2 means no trial or unknown running state. Image validity and
journal match are separate facts. The client requires the native A/B path before
BEGIN; it does not expose the firmware's legacy no-journal file-promotion fallback.

No stage or activation request is automatically retried. Failure after mutation
starts, missing/malformed acknowledgement or unproven readback becomes an
indeterminate result and retires the session. Explicit reconnect and A/B
inspection are required before another decision. New HELLO invokes the native
admin cleanup for interrupted RAM upload; it does not undo an image or journal
already committed. There is no automatic ABORT, reboot, reload or confirmation.

The optional [R110 watchdog contract](https://github.com/Garyu-tt/exoboot/blob/46b741f4f51efd6525c22e1aa53caa2538a34815/docs/exoboot-nyx-ab-watchdog-r110.md)
uses a 20-second laboratory timeout and does not qualify autonomous 60-second
recovery. Both qualification constants remain false; the explicitly acknowledged
manual method is separate. A verified trial journal is not a successful boot.

## Package boundary

`tools/package_exoboot_test.py` produces the supported four-member overlay:
`exoboot-payload.bin`, `bootloader/sys/exoboot-nyx.bin`, `README.txt` and
`SHA256SUMS.txt`. The six-file compiler artifact and a repository source ZIP are
not that package. Companion validates member paths/duplicates, bounded ZIP and
DEFLATE structures, CRC, SHA-256 manifest, image magic/profile and metadata.

Only the exact supported Nyx bytes are sent to the native updater. It does not
install the payload, module files, a modchip image or NAND contents. A valid
unsigned checksum manifest proves consistency, not the publisher's identity.
Safe (`0x53`) is a recognized image classification but is rejected by the manual
Native installer.

## Existing IPMI worker and network boundary

`meapi_http.py` is an operator-running host loopback gateway, not a resident
console HTTPS service. It binds `127.0.0.1` and serves the existing status,
telemetry, screenshot and optional input channels. Demo source remains explicitly
distinct from a physical console.

The new `POST /api/interface` broker passes bounded binary interface envelopes to
the gateway's **existing authenticated KVM worker**. Only that worker signs/sends
USB requests. HTTP handlers do not open another device, change generation or
create another theme owner. Delivery is session-bound and single-use; expiration
before dispatch means not sent, while an uncertain dispatched mutation is reported
unknown and is not replayed. The endpoint checks its loopback authority/origin,
content type and bounded length. It does not expose the native updater.

Successful replies carry `X-Exoboot-Gateway-Epoch`. Initial PROBE establishes
that canonical uint64 value; subsequent requests include the expected value.
The broker compares it under the queue lock before admission. A stale value
returns HTTP 409 with `X-Exoboot-Outcome: not-sent` without calling the USB owner.
A missing/malformed or changed success-response epoch retires the native client's
session; after mutation submission an unverified receipt is indeterminate.

Companion's `GatewayClient` uses that broker; WebView2 embeds the same existing
page. Direct USB and gateway ownership are kept separate, and Guest cannot open a
management gateway because its whole page is not enforceably read-only. The native
app does not install/start Python, Node.js or a second gateway. A matching patched
gateway is required for the new interface; an older gateway may still provide its
original browser page without supporting these commands.

The earlier R67/R67b policy/TLS laboratory contracts do not establish a resident
Wi-Fi management service. Loopback embedding must not be advertised as Wi-Fi
discovery or remote-network pairing.

## Verification boundary

The 0.2.0 tests include strict wire/ZIP/A-B guards, typed telemetry fixtures,
shared registry/router/theme/CAS/lease tests, native dispatcher admission and the
Zephyr adapter's synthetic lifecycle/composition tests. Newly changed tests are
not reported as passed before the R20 gate and actual execution receipts.

No new 0.2.0 binary or physical 100 ms interaction/recovery result is claimed by
this document. Hardware acceptance must identify the installed firmware, test the
supported session/authentication/disconnect behavior and record the exact source
and binary hashes. The owner's reported flash is not such a test. This development
workflow does not automatically flash or reboot the physical Switch.
