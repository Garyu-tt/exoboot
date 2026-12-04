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
Each instance currently selects a separate first-stage payload; a versioned
machine-descriptor handoff and a shared AArch64 runtime launcher are future work.
Do not substitute an NRO or an x86 ISO for the first-stage payload.
The existing loader's size and hardware constraints still apply.

An enabled entry permits only skrillex, skrillex_payload, id, icon and logopath.
Mixed native settings, duplicates of mode/path, malformed mode and invalid
paths fail closed before native launch. Paths are limited to simple .bin names
under bootloader/payloads/skrillex/. A missing payload never falls back to HOS.
The same routing is used by main and extra INI menus and auto launch
(including the existing Nyx return-to-bootloader launch flow).
No new storage writes, physical disk passthrough or changes to HOS trust policy.
Host parser regression is not a Switch firmware build or hardware boot test.
