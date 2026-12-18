# Auxiliary hosted reference diagnostics

These are **x86_64 host reference-engine runs**, separate from the physical
Switch samples. They help locate later guest startup stops while the physical
build, transfer and boot cycle proceeds. They do not satisfy physical Switch
boot, shell or display acceptance. The original-input diagnostics and the
separate musl-input interactive run below retain different input identities.

## Source, compiler and resource admission

The existing Yoda Linux source checkout remained at clean commit `704b711`.
A private shared clone imported the exact `e4d1e19` continuation from a
378,597-byte incremental bundle, SHA256
`6556e6cee72fa3df68166019a9202c42242799a89e23c89454846068dfb6609d`.
A second private worktree imported `84663f7` from an 8,850-byte delta,
SHA256 `cc7f6b53bf726b79250c9ab2e2d7ba647a8cec2e34fbeb065db2a134e5b787a9`.
A third worktree imports approved `1cebe84` from a 9,523-byte delta,
SHA256 `1c98930c07a3220f3ac495ab1ae02bb67860850412eaf42d2bca5d0d20d1eb50`.
A fourth worktree imports combined `abc756f` from an 18,447-byte two-commit
delta, SHA256 `62d0ad6d0dd151f131bb19cd9f6cdbfc538695a9925aa209ae90409aba5894f7`.
A fifth worktree imports combined `80cf903` from a 10,978-byte two-commit
delta, SHA256 `f2c211d8ef015400d5b7063559e7b6a9049aec4a17e62eb836c42dba40857fb1`.
A sixth worktree imports `19f53a8` from a 21,316-byte delta,
SHA256 `63d13b766e52799fda909d06cda1eb2e00ef0beefe199e0f51cb80d20bef6f94`.
A seventh worktree imports `796464f` from a 16,543-byte delta,
SHA256 `0e3b2ce7c54cbdb5583c47181e56b94fc5fc98c75da1e60b35a6dde4960ea7f0`.
The original checkout, baseline reference source and baseline binary remain
unchanged. The reference setup installed no package or toolchain; the separate
musl image build has its own receipts and private output prefix.

The existing extracted GCC is Debian 14.2.0-19, with the existing sysroot and
GNU Make 4.4.1. All builds use the existing `build/ld16-reference` target and
`LDFLAGS=-static`. That target shares `LD16_DIAGNOSTIC_FLAGS` with
`build/aarch64/ld16-fixed-replay`, including diagnostic OS XMM and partial
x87 gates. The expanded compile flags are retained in each `build.log`;
compiler and wrapper hashes are in the build receipts. The baseline ELF
header records machine 62, ELF64 and no interpreter.

The preflight observed more than 12 GiB available memory. Immediately before
each launch, the wrapper required at least 8 GiB available memory and checked
the service/parent cgroup memory limits. Each child has a 4 GiB address-space
cap, disabled core dumps and niceness increased by 10. The guest allocation
parameter remains 1,536 MiB. Captured peak child RSS is about 48 MiB for these
particular stops; this does not change the guest RAM configuration.

## Primary original inputs and bounds

The seven primary-input runs use the exact original physical diagnostic inputs:

- Kernel: 1,168,384 bytes, SHA256 `5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7`.
- Initramfs: 1,063,719 bytes, SHA256 `f70507a9ce1f00baac2b7b4c6b087221154edade07dabd3509e5e231515b355c`.
- Mode `reference`, `--profile16`, 1,536 MiB, 3,200,000,000 retired-instruction
  budget, `--max-calls=440000`, `--progress=4000000`, and `--serial-stdin`.
- The same command line: `console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable`.

For these primary runs, the input FIFO remains open without supplying guest commands. GNU `timeout`
applies a 600-second TERM boundary and five-second KILL grace. Its timeout
exit convention differs from BusyBox on the physical host; no primary-input
run reaches that limit. The alternative musl run below does reach it after
its successful challenge. The wrapper, actual command, source identities,
start/end timing, result and logs are retained separately for each run.

## Observed results and physical comparison

| Source / tree | Reference ELF SHA256 | Host elapsed | Observed stop | Corresponding physical sample |
|---|---|---:|---|---|
| `e4d1e19` / `7b8b79fccba415ee0175eaa6ccc8718739d3b374` | `991ffae02c638d006daa244d7b3e61dc370f8cd2ba4b0840b1de45a60d621b57` | 111.719039 s | Raw 3; MOVUPS at `0x41619d`, retired 121,362,601, calls 29,283 | S21, 163.60 s |
| `84663f7` / `36fea7728180f42bd7913725c7e890fb2a60b83c` | `95022e83eae37dc3738c6962b10af448c45896d08188d0c2b8104a61f1bc48ea` | 111.423989 s | Raw 3; PXOR at `0x4bd2b0`, retired 121,391,020, calls 29,287 | S22, 166.31 s |
| `1cebe84` / `d81c4ca799a0e8ee8f57cfabebccc126f4b9ec89` | `a0e2ba66cc7007b4b317551f21ecccd283cd3f29efd950abd313ae0b7d8c0d4d` | 110.903962 s | Raw 3; MOVLPD at `0x4b9fe6`, retired 121,403,310, calls 29,288 | S23, 166.73 s |
| `abc756f` / `0d8051859c6d4eace60b63ff3eb587da2338bd78` | `497a9824c9f4dd6f61741a30a0aad7b5012b876f5a68df01b4b65147fd041c07` | 111.868600 s | Raw 3; register MOVDQA at `0x4ba8f4`, retired 121,404,351, calls 29,288 | S24, 165.41 s |
| `80cf903` / `f4ab0624e280f06ce96175021de6d8821d08f126` | `42aef1a2af3be949959f5927f8650694a21be88c7460b7050730cb4c8f0dc0ba` | 112.192817 s | Raw 3; memory PCMPEQB at `0x4ba06c`, retired 121,404,804, calls 29,288 | S25, 162.57 s |
| `19f53a8` / `3503f5a647ef346e73b9ddd15f6d0115e3b50fb0` | `4b611f3706ddb9a9771aca85f238e5be6b45fdc6c6e4d56c1ffe2a000eb8bb97` | 112.721790 s | Raw 3; register PCMPEQD at `0x45b2ba`, retired 121,426,998, calls 29,291 | S26, 163.61 s |
| `796464f` / `d873f62d6b95d0ba05a62407930daf08f9f1c338` | `34758a814fb1d8095301d0b1723a2e098ee2fa88961d5fab80c4a2eec9fcd1a2` | 111.459591 s | Raw 3; guest page fault at `0x4e18ce`, retired 121,926,982, calls 29,385 | None in this checkpoint |

The first two reference ELFs are 1,055,912 bytes; `1cebe84` is 1,060,008 bytes.
The `abc756f`, `80cf903`, `19f53a8` and `796464f` ELFs are each 1,060,112 bytes.
For each completed matching physical source, comparison
against the exact physical archive confirms identical final stop lines,
all 16 captured GPRs, the captured instruction window, and the complete guest
UART log. Combined `abc756f` also captures matching 64-byte operand windows
at final RSI/RDI; the two exact `guest-read` lines are in runner.log and the
S24 comparison receipt. Combined `80cf903` matches both operand windows and
all new flags/defined-mask, FX status/MXCSR and 16 XMM byte-array lines against
physical S25. Source `19f53a8` matches every corresponding S26 state line;
its RSI probe returns zero bytes and its RDI probe returns 64. The empty probe
is not a zero-filled buffer, and no cause is inferred from its length alone.
Native replay sync counts are specific to the physical runner and
are not equated to reference-engine execution. These observations do not
establish complete-machine equivalence; each comparison covers only the
reported subset, and the newer fields do not retroactively qualify earlier runs.

The shared guest UART log is 5,269 bytes, SHA256
`dc71335f4043c155fe9bfb6d902a8e6de197f337fe85059c9f2c76c03c6b6e1d`, ending with
`Run /init as init process`. No primary-input run shows the init-script body, a guest
prompt or a command/response. There is no host-reference display acceptance.

Approved `796464f` passes the preceding register PCMPEQD/MOVHPS path and then
reports a guest page fault: opcode `e8`, linear `0x7ffe16955758`, eight-byte access,
PF error `7`, user CS `0x33`, RSP `0x7ffe16955760`. Its complete fault/control/table
diagnostics and all 16 GPRs are preserved in
[796464f/run-01/runner.log](796464f/run-01/runner.log). This fault path does not
emit the unsupported-instruction-only XMM and operand probes; those fields are
not inferred. The source was published as metadata variant `4bc036c8`, identical
tree `d873f62d`, with three successful exact-head workflow runs. The receipts'
`pcmpeqd27` filenames identify that source iteration, not physical sample 27:
the planned physical musl attempt reuses source `19f53a8` instead.

## Alternative musl input — hosted only

One separate run reused the already built `19f53a8` reference executable and
the same kernel, RAM/profile, resource guards and execution limits. It replaced
only the initramfs path/hash with the reproducible 118,215-byte musl image,
SHA256 `76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08`.
Its source, executable, image and unchanged launch bounds are recorded in
[setup.json](alternative-musl-19f53a8/setup.json) and
[started.json](alternative-musl-19f53a8/run-01/started.json).
The [build evidence](../p0-musl-shell-20261218/README.md) is separate from guest execution.

The guest emitted the `/init` body marker
`Skrillex P0 RAM shell; type commands after the prompt.` and `skrillex-p0# `.
The initial 5,337-byte prompt prefix, observed at 03:01:52 UTC, was recovered
from the later append-only log and checked against the earlier observed hash;
it is not represented as an independently saved file at that earlier time.
A strict snapshot suffix guard subsequently failed because the kernel appended
`random: crng init done` after the prompt. Both prefix files and the guard-failure
qualification are retained; that snapshot attempt sent no input and started no run.

After explicit authorization, the operator checked the live timeout/runner PIDs,
process starttimes, executable path/hash, exact argv, stdin FIFO identity, raw
status absence and observed prompt prefix. One nonblocking bounded write sent
the 157-byte challenge, nonce `a819fa154b1adb52`, at 03:04:53 UTC. The preserved
[request](alternative-musl-19f53a8/challenge-01/request.bin) does not contain
the expected architecture, kernel-release or arithmetic-result lines. The
[raw response](alternative-musl-19f53a8/challenge-01/after.serial) has unchanged
prefix bytes followed by a formatted nonce block, the standalone results
`x86_64`, `6.12.117-skrillex-p0`, `ARITH=346`, the matching end marker and a
subsequent prompt. The [challenge receipt](alternative-musl-19f53a8/challenge-01/receipt.json)
records the identity checks and single write. This verifies interactive command
execution for this hosted guest only. Counters/state are not compared to the
different original initramfs as a regression-equivalence claim.

The initial wrapper and raw result retained static no-input-plan fields even
after that separately authorized event. They are preserved byte for byte;
[input-history-qualification.json](alternative-musl-19f53a8/input-history-qualification.json)
and the challenge receipt explicitly record the actual one-write history.
No second challenge was sent. The configured GNU timeout ended the run with
raw 124 after 600.008843 seconds. Its final 5,643-byte UART is byte-identical to
the successful response, SHA256
`d4cfd3dccca8c746b4a496a83ec9bbd6ed0c7ee7afdc5e195bf41e23a2b67869`.
The last printed progress is 468,148,602 retirements / 315,075 calls, not exact
totals at termination; no unsupported/page-fault stop was emitted. See
[termination-qualification.json](alternative-musl-19f53a8/termination-qualification.json)
and the mechanically checked [hosted observation](alternative-musl-19f53a8/hosted-observation.json).
This successful hosted challenge remains separate from physical Switch and
display acceptance.

Elapsed times come from different hardware and execution backends. They are
useful for scheduling the auxiliary diagnosis alongside the Switch cycle;
they are not a same-hardware emulator benchmark or a performance ranking.
Physical confirmation remains required for every claimed Switch result.

The exact file identities are in [manifest.json](manifest.json). Mechanical
comparison receipts are [e4d1e19/comparison-to-physical-s21.json](e4d1e19/comparison-to-physical-s21.json),
[84663f7/comparison-to-physical-s22.json](84663f7/comparison-to-physical-s22.json),
[1cebe84/comparison-to-physical-s23.json](1cebe84/comparison-to-physical-s23.json),
[abc756f/comparison-to-physical-s24.json](abc756f/comparison-to-physical-s24.json)
[80cf903/comparison-to-physical-s25.json](80cf903/comparison-to-physical-s25.json)
and [19f53a8/comparison-to-physical-s26.json](19f53a8/comparison-to-physical-s26.json).
The isolated runtime workspace is
`/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492/p0-reference-e4d1e19-95a313b70492/`;
the later worktrees are its `variant-84663f7/`, `variant-1cebe84/`,
`variant-abc756f/`, `variant-80cf903/`, `variant-19f53a8/` and `variant-796464f/`
directories; the alternative run lives in `alternative-musl-19f53a8/`. The source bundles
also remain in `/workspace/scratch/95a313b70492/reference-probe/` and the
isolated Yoda workspace. No FIFO or binary was copied into this evidence set.
