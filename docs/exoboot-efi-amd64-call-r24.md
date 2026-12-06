# EFI AMD64 service-call marshalling R24
Generate guest-only service addresses for the 64-bit Boot Services table.
A runtime intercepts an aligned RIP in the reserved range, checks the
Microsoft x64 ABI stack entry, captures RCX/RDX/R8/R9 and the fifth
argument when required, dispatches a known slot and simulates RET with
EFI_STATUS in RAX. Invalid stack or trap entry rejects before dispatch.
Unsupported status calls return EFI_UNSUPPORTED; non-status services
are not implemented. Caller owns address reservation, real CPU trap,
paging, instruction fetch validation and service state. Host fixture
uses synthetic registers and guest RAM only. No source copied from
Skrillex, no actual runtime linkage or EFI execution.
