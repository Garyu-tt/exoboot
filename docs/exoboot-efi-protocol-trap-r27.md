# Unified EFI method routing R27
Fixed guest-only method cells, each with a trusted callback and arity
1..5. Routes Boot Services or registered protocol methods through the
AMD64 calling convention, checks stack and return addresses, rejects
misaligned method entries and boot-range collisions. Host integration
fixture resolves Block I/O via HandleProtocol and reads through a
serialized method pointer and the actual virtual optical backend.
No real CPU trap registration, guest instruction execution, arbitrary
method ABI or direct Skrillex linkage. Callers must reserve trap ranges,
freeze mappings and validate subsequent guest fetch. GOP/file adapters
can be registered later using the same callback shape.
