# Reproduce the scoped R03 host validation

Run these commands from the **repository root on a Linux development/QA host**.
They exercise synthetic management clients, fake frames, and ephemeral loopback
HTTP/WebSocket servers. They do not open USB, run the production gateway, compile
the application/firmware, install an SDK, or use a normal Windows profile.

## Recorded result and environment

The published result is **87 tests passed, zero failures/errors/skips**, exit 0.
It used Python 3.12.16 and the already available websockets 16.0. No dependency
was installed for that run. Missing optional websocket support causes explicit
skips in the relevant fixtures; a skipped run must not be reported as 87 passed.

The repository CI independently uses Python 3.12 and the existing pinned
`tools/exoboot/requirements-web.txt`. Its dependency installation and broader
before/after-dependency Python discovery are unchanged by R03. A future CI result
must be identified separately from the exact local result archived here.

## Verify the reviewed inputs and run once

The portable runner verifies the source-freeze SHA-256 and all nine source/test
file hashes before executing the same 13 test modules. It refuses an existing
output directory, so rerunning cannot overwrite the published evidence.

```sh
python3 design/exoboot-ui-r03/review/host/run_host_regressions.py \
  --reviewed-freeze 50c4c8b277f77de435c2faac08fec47d6c9638fc071ec5746039e8ef07cb0e38 \
  --output build/qa/r03-host-run
```

Choose a different unused output path for a later run. The new directory receives
the complete log and JSON result. The process limit is 180 seconds; a timeout is
reported as a timeout, not a partial pass.

The runner was adapted only for the published repository location and separate
result output. Its source-pin checks, test list, timeout, and receipt schema are
the same as the executed workspace runner. This portable wrapper was source
reviewed during packaging; the 87-test result belongs to the original runner
recorded in `EVIDENCE_PROVENANCE.json`, not an additional unreported rerun.

## Direct command

For an already verified checkout, the underlying command is:

```sh
PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=tests:tools/exoboot python3 -m unittest -v \
  test_meapi_interface test_meapi_interface_http test_meapi_interface_lifecycle \
  test_meapi_kvm test_meapi_kvm_pad test_meapi_kvm_power test_meapi_window \
  test_meapi_reconnect test_meapi_gateway test_meapi_http \
  test_meapi_browser_control test_meapi_browser_power test_meapi_ws
```

This direct command does not itself compare the source manifest or write a JSON
receipt. Use the portable runner when collecting review evidence.

## Reading the evidence

- `host-source-freeze.json` is the exact approved final source snapshot.
- `host-import-provenance.json` describes the initial donor import. The later
  FULL/sequence correction and the final HTTP allowlist are identified by the
  final freeze and review notes; initial import hashes are not final file hashes.
- `HOST_PEER_REVIEW.md` records the independent source review and closed finding.
- `HOST_VALIDATION.md`, `host-regressions.json`, and `host-regressions.log` record
  the actual execution and its limits.
- `EVIDENCE_PROVENANCE.json` preserves original artifact hashes and distinguishes
  byte-exact copies from the two portability-only adaptations.

The pre-execution source manifests intentionally retain their historical
`tests_executed`/`executed_tests` flags. The later execution receipts provide the
test result without changing the approved manifest hashes. Neither those tests
nor the presence of a host endpoint proves that an installed console has the
optional firmware theme owner/dispatcher.
