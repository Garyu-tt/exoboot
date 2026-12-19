# Mandatory privileged-GP and divide-fault builder gates

The experimental integrated-runtime builder now requires the newly qualified
MOV CR/INVLPG #GP and DIV/IDIV #DE controls from its supplied frozen source.
Previously neither target appeared in its continuation gate list; a successful
package build could therefore omit these exception controls.

This change starts from Exoboot
`29d1c2ee29c332af4e8fc2a26a633fd8403da184`. Its contract was checked against the
integrated Skrillex source `836da3c49af62fcd72bdb059a759f252e55ad17a`, tree
`7d513c0cfa897af2200210c573487e21242b0da1` (published source prefix `dd8a8a73`).
The builder continues to require the caller's exact clean source commit/tree
and source-bundle digest; this change does not substitute a fixture checkout.

## Required fresh executions

Both new AArch64 controls use the existing `qualify_full_profile_gate` helper:
the five experimental CPU definitions, fresh AArch64 numeric libraries from
the new build output, and `qemu-aarch64 -cpu cortex-a57`. Every required marker
must appear exactly once as a whole stdout line.

`privileged-general-protection` builds `aarch64/x64-privileged-gp` and requires:

```text
CPL3 privileged reference: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS
CPL3 privileged native: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS
```

`divide-fault` builds `aarch64/x64-divide-fault` and requires:

```text
DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS
DIV/IDIV #DE mode=1 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS
```

A separate `amd64-divide-oracle` gate requires an AMD64 build host. It creates
a new `host-divide-controls` directory, builds its own host numeric libraries
with explicit `/usr/bin/cc`, `/usr/bin/c++` and `/usr/bin/ar`, and builds
`x64-divide-fault` with the same five experimental definitions. It executes
that freshly built binary directly and requires both its host oracle and
guest-reference result:

```text
Native AMD64 DIV/IDIV oracle: cases=80 faults=56 vector=0 error=0 preserved operands PASS
DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS
```

An ARM-only result cannot satisfy this host gate. A reused host output
directory or a non-AMD64 host refuses before any build command. As with the
existing gates, command failures stop qualification; the command log retains
argv, exit status and stdout/stderr hashes. The continuation receipt records
the binary hash, exact markers, CPU definitions and library paths.

## Scope and unchanged behavior

The new executions are required only for `experimental-amd64-v1`. Conservative
selection, direct/two-way/dense cache defaults, runtime compiler flags and all
memory budgets are unchanged. No additional guest capability, guest patch,
runtime retry or instruction shortcut is introduced here.

The already-built native07 package remains bound to its original builder
`4b5f7e9a59209e3c45c6eeb233474ebcb5ad8462`. This work does not modify or relabel
that builder, its runtime outputs, the running S34 attempt or the prepared
S35 artifact pins. A future full runtime build must generate a new audited
package and fresh artifact pins.

## Focused offline evidence

The existing `tests/native06_builder_gates.py` was extended. Before the builder
change it refused with the concrete missing-gate list:

```text
{'missing': ['divide-fault', 'privileged-general-protection'], 'unexpected': []}
```

After the change, the same focused suite passed **81 controls**, stderr empty.
`before.stderr` retains the omission witness; `after.json` retains every case
and the exact builder/test hashes. Coverage includes:

- Literal new target/marker contracts and full-profile/fresh-library argv.
- Missing, duplicate and substring markers in the actual qualification helper.
- Direct host-oracle execution with separate host libraries; refusal of absent
  oracle/reference lines, wrong case totals and an ARM-only marker set.
- Build/execution refusal propagation, reused host output and non-AMD64 host.
- Existing continuation controls and the real shell-wrapper argument-forwarding
  check, including spaces and shell metacharacters.

This is a builder-contract qualification: Make, QEMU and host CPU invocations
are recorded stand-ins. Only the existing argument-printing wrapper is actually
executed. No runtime build, CPU oracle, guest execution, WSL operation, staging,
network operation or physical Switch action was performed in this lane.

## Subsequent absent-map user-I/O gate

The next source candidate also fixes diagnostic CPL3 IN/OUT when the checked
TSS I/O permission map is absent. The builder now requires
`aarch64/x64-user-io` with the exact reference and native `cases=228` markers,
using the same complete CPU profile and fresh AArch64 numeric libraries.
Its guest cases check denied operations, precise IRET, present-map refusal,
fetch priority and unchanged CPL0 port behavior.

`with-user-io.json` records **88 focused controls PASS** against builder
SHA256 `64b8876d84d3ab8ef5d1874b968d668c019ac9c36a85d25511fdc3b2d4f55058`;
stderr is empty. The original 81-control receipt remains unchanged.

The separate native AMD64 port oracle is deliberately absent from the builder
and CI. It needs a successful same-process deny-only IOPL/port-permission
preflight on a capable engineering host; its independent receipt belongs to
the source qualification. Runtime builds here execute synthetic guest port
controls under QEMU, without executing host IN/OUT instructions.
