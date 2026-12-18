# S33 preparation — 2026-12-18

Base Exoboot: `c4d3180de67892dda3a6351cca3d0265c00ce961`.
Root owns transfers, build execution and hardware. This lane prepares code and
bounded local controls only; no physical action or new GPU capture is added.

## Mandatory original-loader CPU initialization gate

The experimental CPU-profile builder now verifies the preserved original
loader spans and builds/runs both `x64-stock-cpu-init` and
`x64-stock-cpu-init-probe` under `qemu-aarch64 -cpu cortex-a57`. Each must exit
zero and emit the exact line `Original loader vendor/raw/active/ISA path: PASS`.
The fixture is from Skrillex local `f4b825e`, integrated by root as `51fe776`;
its make fragment owns the five probe flags and explicit numerical libraries.
The default witness is built without globally passing the probe flags.

This new gate retains the old `x64-stock-isa-gate`. The old classifier seeds
usable features, so it did not cover the original loader's unknown-vendor
branch. The new fixture executes 2,743 preserved instruction bytes from ten
spans, including vendor dispatch, raw/active feature initialization, ISA
calculation and the original property branch. Its production probe identity
must reach ISA level 1; the default profile retains its conservative identity.
This is a fault-finding profile, not release ISA qualification.

The original-loader verifier runs before experimental library compilation;
the two runtime witnesses run before general controls and packaging. Failure
or a missing marker stops the build. New commands and raw stdout/stderr are
included in the builder's existing records. No old receipt qualifies the next
CPU freeze. The exact final CPU/source bundle and runtime pins remain root-owned.

## Local preparation status

Builder Python syntax passes. This workspace has no AArch64 compiler or
`qemu-aarch64`; the newly mandatory execution gates must pass in the actual
next builder run. S31, S32 and the existing memory admission AWK remain byte
identical. Launcher details and local predecessor controls follow in the
separate launcher preparation commit.
