# R03 host shared-interface validation

The reviewed host adapter passed **87 synthetic Python tests: zero failures,
errors, or skips**, process exit 0. This is host-protocol and lifecycle evidence;
it does not establish support in a connected console, live theme synchronization,
or physical write/rollback behavior.

## Reviewed identity

- Public source base: PR277 `aaa0acc8e060c3acb1d8448ba2ee458674650e17`, tree
  `f02bb8a61d99320a084a8dba1ee5c11a489d2be9`.
- Original host donor: isolated integration
  `88caf8a684a0e04f5938b4895a2f1224573c8318`; the donor firmware owner and
  dispatcher were **not** imported.
- Final approved nine-file source freeze:
  `50c4c8b277f77de435c2faac08fec47d6c9638fc071ec5746039e8ef07cb0e38`.
- Final management Client SHA-256:
  `b7675b512923912c583af140917fa1b1b65e0a74edf933ccaf714e99832f109f`.
- Final lifecycle fixture SHA-256:
  `a094996ec0bcab705e76d19baab18832225c840d917a96fda10dd6300cc6bc1b`.

Root reviewed Client/worker/reconnect/HTTP changes. An independent native-UI
peer verified the broker, sequence handling, ownership, and all final file
hashes before root authorized this run. Review found and closed a real donor
edge case: mux FULL does not consume the request sequence. The adapter now
continues normal KVM only after safely dispatched DENIED/BAD_REQUEST optional
probe replies. FULL or an unknown link status retires that Client and requires
the existing manual-reopen path, with no replay. The regression checks both
subsequent signed INFO at sequence 3 and refusal to use a retired Client.

## Actual execution

The approved runner first verified the freeze hash and each source/test file's
length and SHA-256. It then ran the 13 listed unittest modules with a 180-second
process limit, without installing dependencies. Environment: Python 3.12.16,
existing websockets 16.0. Start: `2026-12-17T04:43:37.314518+00:00`.
Unittest duration: 9.943 seconds; total runner duration: 10.253773 seconds.

| Coverage | Tests | Result |
|---|---:|---|
| New interface framing, HMAC, bounded FIFO, deadlines, epochs | 13 | Passed |
| New exact loopback HTTP endpoint and admission rules | 8 | Passed |
| New optional-interface/KVM compatibility and sequence lifecycle | 7 | Passed |
| Existing KVM, pad, power, and transfer-window behavior | 23 | Passed |
| Existing reconnect and headless gateway lifecycle | 13 | Passed |
| Existing HTTP/telemetry/static resources | 11 | Passed |
| Existing browser control, browser power, WebSocket streams | 12 | Passed |
| **Total** | **87** | **87 passed; 0 skipped** |

`host-regressions.log` is the complete 9,561-byte console output, SHA-256
`099381b901b031202fc91dddb77e22b7b94eb1420feede059f3fc0c8a106ac1f`.
`host-regressions.json` records the exact module list, environment, approved
source hash, exit code, duration, and log hash. The log contains no private
absolute paths or host/user identifiers. The pre-execution freeze deliberately
retains its original source-review flags; subsequent execution is recorded in
these separate receipts, without changing the approved manifest.

## Reproduction

From the source repository, with Python and the existing optional websockets
dependency available:

```sh
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=tests:tools/exoboot python -m unittest -v \
  test_meapi_interface test_meapi_interface_http test_meapi_interface_lifecycle \
  test_meapi_kvm test_meapi_kvm_pad test_meapi_kvm_power test_meapi_window \
  test_meapi_reconnect test_meapi_gateway test_meapi_http \
  test_meapi_browser_control test_meapi_browser_power test_meapi_ws
```

The checked runner is `run_host_regressions.py` alongside the receipts; it
requires the explicit approved `--reviewed-freeze` value and a new `--output`
directory. See `VALIDATE.md` for repository-root commands. No production gateway
is launched. Tests use in-memory management exchanges, synthetic frames, and
ephemeral loopback HTTP/WebSocket servers. No USB library is opened, no console
command is transmitted, and no C++/firmware compilation or Windows interaction
is part of this run.

## Remaining integration boundary

The browser presentation adapter and its current R02 wiring are separately
owned and reviewed. This result does not claim their DOM/visual acceptance.
The public firmware base lacks the MA_INTERFACE dispatcher; a compatible
firmware owner remains a runtime-negotiated dependency. Known registry IDs are
supported by the existing ABI, but dynamic remote module enumeration is not.
This change does not add a second theme owner, a pairing authority, or OS/runtime
providers. It preserves the existing local-gateway trust boundary and the
Companion's own Guest/offline gates.
