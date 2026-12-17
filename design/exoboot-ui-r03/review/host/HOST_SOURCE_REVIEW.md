# R03 shared-interface host import — source review

Status at source freeze: self-review complete; peer review and execution were
pending. Subsequent independent peer review passed, and root-authorized R03
execution passed 87 tests with zero skips; see `HOST_VALIDATION.md` and the
separate complete log/JSON receipt. No C++ or firmware compilation, USB operation,
or physical-console write was performed. Historical donor tests are not counted
as new R03 execution evidence.

## Provenance and implementation boundary

The public base is PR277 commit
`aaa0acc8e060c3acb1d8448ba2ee458674650e17`, tree
`f02bb8a61d99320a084a8dba1ee5c11a489d2be9`. The local checkout anchor is only a
workspace transport mechanism, not a proposed GitHub parent. The donor is the
isolated, previously reviewed integration commit
`88caf8a684a0e04f5938b4895a2f1224573c8318`.

`host-import-provenance.json` records the imported paths and original hashes.
`host-source-freeze.json` pins all nine source/test files for this review. Its
current SHA-256 is
`50c4c8b277f77de435c2faac08fec47d6c9638fc071ec5746039e8ef07cb0e38`.
The published Companion and donor firmware copies of `core`, `catalog`,
`theme`, and `wire` headers and C sources are byte-identical. This comparison
establishes the existing wire definition; it does not establish installed
firmware support.

The import adds `meapi_interface.py`, the existing Client's typed interface
method, bounded HTTP handling, and lifecycle hooks in the existing KVM worker
and SessionState. The standalone gateway already creates those classes and
needs no second worker or changed startup path. The existing Web codec
`interface-wire.js` is copied byte-for-byte. All R02 static resources and CSP
are preserved; the exact `/interface-wire.js` and root-owned `/interface-theme.js`
paths are added to the static allowlist. Root separately owns Web presentation and opt-in wiring.

There is no import of `interface_owner.c`, `bdk/usb` dispatch, firmware command
whitelists, native settings persistence, runtime code, or a new MEAPI opcode.
The public firmware in this source base does **not** dispatch MA_INTERFACE.
Consequently the ordinary public firmware must report the optional interface
unavailable while retaining its supported KVM functions. The private donor's
successful build is not proof of the user's installed firmware identity.

## Admission and ownership review

- The only binary endpoint is `POST /api/interface`. Its body admits the six
  already-defined ABI1 commands under opcode `0x21e`: PROBE, SNAPSHOT, EVENTS,
  MUTATE, FEATURE_READ, FEATURE_CHANGE. It is not an arbitrary management
  signing endpoint; update/power opcodes and extra bytes are rejected.
- The endpoint remains bound to numeric loopback. It requires the exact Host,
  same Origin, `application/octet-stream`, `X-Exoboot-Interface: 1`, one
  canonical Content-Length in 12..480, and a valid fetch-site context when that
  header exists. Transfer-Encoding, duplicate authority/length/epoch headers,
  Expect, redirects to other paths, and cross-site requests are not accepted.
  There is no CORS relaxation. Body reading has a total one-second budget.
- Host access uses the existing local gateway trust boundary. It is not new
  pairing, per-browser owner authentication, or multi-user access control.
  All USB interface requests, including reads and capability negotiation,
  still use the existing Client's challenge/HMAC session and sequence counter.
  Companion independently rejects these owner actions in Guest/offline modes;
  the browser codec is read-only. The server must not claim to infer a
  Companion client's Guest preference from an HTTP request.
- Only the existing KVM worker attaches the broker after authenticated INFO.
  HTTP threads queue immutable, bounded requests; the broker stores the
  worker thread identity and exact Client instance. `service_one` runs between
  KVM chunks or pacing intervals. No HTTP thread claims USB or signs packets.
- Session reset retires queued work as not sent, marks an in-flight mutation
  unknown, drops the previous Client identity, and increments the existing
  gateway epoch. The queue admits at most eight jobs including its active job.
  HTTP waiting is bounded by two seconds; the added USB exchange uses one
  1.5-second total deadline with a 500ms write cap. Ordinary screen-transfer
  timeouts and transport reconnect policy remain unchanged.
- The expected `X-Exoboot-Gateway-Epoch` is a canonical unsigned decimal uint64.
  It is mandatory for commands 2..6 and optional only for the first PROBE.
  Supplied epochs, including on PROBE, are compared under the broker queue lock
  before admission. A stale epoch produces HTTP409/not-sent. A successful
  reply carries the admitted epoch. This gateway session identity is separate
  from the console theme owner's epoch/revision in the binary payload.
- Mutations are commands 4 and 6. An expired queued mutation never starts.
  A deadline reached after dispatch, a retired session, or an unusable receipt
  is reported unknown when execution may have happened. Late worker completion
  cannot replace an already finished HTTP result. Nothing requeues or retries
  a mutation. The existing Companion gateway client already treats unknown
  delivery as indeterminate and requires fresh owner-state observation.
- A rejected or malformed optional PROBE produces InterfaceUnavailable and
  leaves normal capture available for dispatched DENIED/BAD_REQUEST receipts.
  Peer review found that mux FULL is pre-admission and does not consume the
  sequence (`meapi_mux.h`/`meapi_link.h`). FULL and unknown statuses therefore
  retire the Client and reach the existing terminal/manual-reopen policy; they
  are not swallowed as an unsupported optional feature. The focused fixture
  covers DENIED, BAD_REQUEST, FULL, and unknown status without replay.
  An actual transport timeout remains an I/O
  failure handled by the existing reconnect boundary; continuing the same
  uncertain USB stream would be incorrect. No synthetic success is advertised.

## Theme and registry contract

`capabilities.interface` means a valid authenticated interface handshake on
the current worker epoch, not that every provider exists. The browser and
Companion must separately require schema1, registry ABI1, 30 fields, a bounded
nonempty supported mask, and `EXUI_CAP_THEME == 2u` (mask `0x00000002`).

Owner snapshots and deltas retain the canonical field validation, version,
CAS, save/cancel/restore, preview lease, and event-gap rules. The browser codec
only constructs PROBE/SNAPSHOT/EVENTS and uses BigInt owner versions. A host
broker owns delivery bookkeeping, not configuration values or a second theme
owner. Renderer support still limits which observed fields can be applied.

FEATURE_READ/CHANGE address existing, known stable registry IDs. ABI1 has no
remote registry/module enumeration command. This import does not make an
unknown module catalog remotely discoverable or add unavailable OS providers.
The firmware dependency remains an independently accepted owner/dispatcher
implementation of this exact contract, negotiated at runtime. No host flag,
INFO route, PING word, key-file presence, or reported flash substitutes for it.

## Targeted regression source

Two donor test modules cover framing, real Client HMAC use, exact FIFO worker
ownership, epoch admission, queued cancellation, ambiguous delivery, strict
HTTP headers, and the limited endpoint. A new lifecycle module specifically
checks the import's regression risk: unsupported/malformed PROBE retains a
published synthetic frame; demo does not advertise support; real I/O failure
reaches the existing reconnect boundary; a queued request is processed by the
same Client and sequence stream between capture chunks; SessionState reset
retires its old epoch. No test opens a production USB owner.

After peer approval, the scoped Python command from the source root is:

```sh
PYTHONPATH=tests:tools/exoboot python -m unittest -v \
  test_meapi_interface test_meapi_interface_http test_meapi_interface_lifecycle \
  test_meapi_kvm test_meapi_kvm_pad test_meapi_kvm_power test_meapi_window \
  test_meapi_reconnect test_meapi_gateway test_meapi_http \
  test_meapi_browser_control test_meapi_browser_power test_meapi_ws
```

The browser-control tests use the existing optional websockets dependency.
Missing optional support must be reported as a skip, not installed globally or
counted as a pass. Root separately reviews/runs the JS replica and current R02
browser wiring. This source review does not claim new runtime, physical theme
synchronization, latency, persistence, or rollback acceptance.
