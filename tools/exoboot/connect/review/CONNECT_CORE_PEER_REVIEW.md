# Connect core independent source review

Scope: `tools/exoboot/connect/include/connect/core.hpp`, `src/core.cpp` and
`tests/core_tests.cpp` in the isolated Exoboot visual R02 tree based on
`46b741f4f51efd6525c22e1aa53caa2538a34815`. Read-only review only; no fixture,
compiler, Windows process, gateway or device operation was run.

| File | SHA-256 reviewed |
| --- | --- |
| `include/connect/core.hpp` | `5cf09fe78ae1e8505998e45eed11629c38d5d6c3318938647f217fdcd0d7a432` |
| `src/core.cpp` | `2c6183cfdbfe504ee9440b95e8a751e1a3da7bc9eee559d8c58d9799613af36e` |
| `tests/core_tests.cpp` | `fd393f189c7919e4784089e703ae56585cba5d908c16416a1c9b2d021f992463` |

No blocking defect was identified in this scope. URL admission keeps the exact
numeric loopback authority and canonical decimal port, rejecting alternate
hosts, credentials, paths, query/fragment and embedded control data. The JSON
parser has bounded body/string/node/depth handling, rejects duplicate decoded
member names, validates UTF-8/surrogates and checks required integer/boolean
types. Schema/source, epoch, frame and power-state relationships gate the
typed result. Unknown extensions remain bounded.

The reducer gives offline/pause/configuration/freshness priority over cached
readiness. Demo/PnP presence alone does not promote the view to Ready. Guest
observation does not permit opening the control page. Explicit opening uses a
nonzero request ticket, an observation from that request or a newer one, the
same endpoint/configuration/epoch and current reducer admission. The notification
key is presentation deduplication only, not authorization. Tests cover these
boundaries and truncated/contradictory input; their execution remains pending.

This report does not review the entire WinHTTP, UI thread or platform layer and
does not claim signed/authenticated device evidence from local JSON alone.
Actual transport, integration and runtime acceptance remain separate gates.
