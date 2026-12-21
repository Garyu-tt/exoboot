# Native09 bounded CPU controls

## Status and provenance

This is the offline preparation of the native09 dispatcher, derived from the
reviewed native08 dispatcher on Exoboot commit
`8bd4f04a796803c01815cf7928b086c632d6af84` (tree
`a9949e03b333b7437e86527e5e508ffd2e97d098`). The exact-completion-JSON closure
check from native08 is retained. The native08 files are unchanged.

All **20 native09 build and binary pins remain unresolved**: source commit,
source tree, builder commit, builder file SHA-256, and the byte count/SHA-256
pair for each of the eight controls. `run` refuses these placeholders before
an external command or record creation. The physical operator must audit the
completed build before making a sealed copy. This preparation performs no
device access, transfer, guest execution, or physical CPU qualification.

## Eight controls

The dispatcher runs the following standalone controls sequentially, stopping
on the first unsuccessful result. The run-once directory prevents a second
batch from starting against the same staging directory.

| Selector | Staged binary |
| --- | --- |
| `pf` | `x64-pf-continuation` |
| `gp` | `x64-user-gp` |
| `movs` | `x64-movs-page` |
| `dense` | `cache-density-dense` |
| `privileged_gp` | `x64-privileged-gp` |
| `divide_fault` | `x64-divide-fault` |
| `user_io` | `x64-user-io` |
| `lea` | `x64-lea-address` |

LEA acceptance requires exit zero, empty stderr, and exactly these three lines,
with no missing, repeated, or additional output:

```text
LEA address32/64 mode=0 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS
LEA address32/64 mode=1 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS
LEA refusal/length controls=7 PASS; native AMD64 oracle unavailable on this host
```

These are the AArch64 output requirements. An AMD64 native-oracle marker does
not satisfy the physical LEA predicate. The other seven output contracts are
unchanged from native08.

## Admission and S34 closure

Admission subtracts CMA from `MemFree` and then reserves **128 MiB for the host**
plus a separate **104 MiB control envelope**: 64 MiB address space, eight files
capped at 4 MiB each, and 8 MiB for records and supervision. It gives no guest,
RSS, cached-memory, shared-memory, or swap credit. Each control retains a
64 MiB address-space cap, 2 MiB stack, 30-second CPU limit, 60-second wall limit,
2-second termination grace, zero core-file limit, and bounded file output.

The existing `prepare_priority` implementation renices the dedicated owner
shell to 19 before it forks. It checks the same process start time and verifies
nice 19 from `/proc` before execution. It does not call the unavailable `nice`
applet; a missing or failed `renice` refuses the batch before a control starts.

The guard is bound to the S34 closure reported by the physical owner:

- raw status `3`, end `2026-12-19T02:08:47Z`;
- original runtime SHA-256
  `4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d`;
- boot ID `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, runner PID `31202`,
  start tick `8978916`, and start UTC `2026-12-18T23:36:13Z`.

The exact raw status and end time are constants. Different command arguments
are rejected before external access. At execution, the dispatcher still
requires exact recorded S34 identity, the original runtime hash, the complete
deterministic `p1-s34-completion-v1` JSON, the matching supervisor completion
line, all four former owner PIDs absent, and no known guest process. It checks
closure, host identity, binary seals, and memory around the sequential controls.
An absent or altered S34 record causes refusal.

## Offline validation

Run from the repository root:

```sh
sh -n tools/p1/native09_cpu_controls.sh
python3 tests/native09_cpu_control_plan.py
```

The focused suite passes **130 checks**, including all 20 individual unresolved
pins, exact closure arguments, the revised memory boundary, strict LEA markers,
invalid completion records, first-failure stopping, run-once reuse, and priority
handling. Its whole-batch scenarios use clearly labelled synthetic closure and
admission with sealed shell fixtures. The absent-nice scenario executes the
real host `renice` on a dedicated child shell; a failing-renice scenario proves
that no CPU fixture is started and no run-once marker is consumed.

`validation.json` records the command results, exact script/test hashes, and
the complete offline case list. These results do not establish native09 target
CPU execution, BusyBox compatibility on the console, or physical Ubuntu/KDE
progress. Physical execution remains a separate step owned by the root agent.
