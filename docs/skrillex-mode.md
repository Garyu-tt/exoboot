# Optional Skrillex mode (stage 1)

The Exoboot fork owns per-entry dispatch; Skrillex owns guest ISA and hardware.
Existing HOS, L4T and ordinary payload entries are unchanged when `skrillex`
is absent or set to `0`. The explicit experimental mode:

```ini
[Arch x86-64]
skrillex=1
skrillex_payload=bootloader/payloads/skrillex/arch.bin
id=arch
```

This routes to a dedicated compatible first-stage payload using the existing
payload loader. It does not execute a guest ISO or boot an x86 OS by itself.
Payload-only entries select a separate first-stage payload. Stage 2 below adds
an optional V1 machine-path descriptor; the shared AArch64 runtime launcher is
not implemented by this descriptor.
Do not substitute an NRO or an x86 ISO for the first-stage payload.
The existing loader's size and hardware constraints still apply.

A stage 1 payload-only entry permits only skrillex, skrillex_payload, id, icon
and logopath. Stage 2 adds skrillex_machine.
Mixed native settings, duplicates of mode/path, malformed mode and invalid
paths fail closed before native launch. Paths are limited to simple .bin names
under bootloader/payloads/skrillex/. A missing payload never falls back to HOS.
The same routing is used by main and extra INI menus and auto launch
(including the existing Nyx return-to-bootloader launch flow).
No new storage writes, physical disk passthrough or changes to HOS trust policy.
Host parser regression is not a Switch firmware build or hardware boot test.

## Stage 2: shared launcher and machine descriptor

```ini
[Arch x86-64]
skrillex=1
skrillex_machine=skrillex/machines/arch.ini
id=arch

[Windows x86-64]
skrillex=1
skrillex_machine=skrillex/machines/windows.ini
id=win
```

Both default to `bootloader/payloads/skrillex/runtime.bin`. An explicit
`skrillex_payload` can override this path; old payload-only entries remain
supported. With `skrillex_machine`, the image must contain a V1 slot in its
last 144 bytes, reserved by the launcher linker: bytes 0–7 ASCII `SKRHAND1`,
8–11 little-endian version 1, 12–15 zero length, 16–143 zero path buffer.
Exoboot validates the entire blank slot and copies the selected machine path
into the loaded image before the existing relocation. The path length excludes
NUL, is little-endian, and remaining bytes stay zero. The payload must have
code before the trailer. Launcher code uses its linker-defined trailer symbol,
not an assumed physical address. No SD writes. The parser rejects paths outside
`skrillex/machines/<simple-name>.ini`, stale slots, duplicates and mixed native
options. This ABI only identifies the machine file: reading its contents,
starting the AArch64 runtime, firmware and disk/ISO support remain unimplemented.
