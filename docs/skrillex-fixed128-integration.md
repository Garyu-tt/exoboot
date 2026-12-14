# Isolated Profile15 Fixed128 qualification

This draft is stacked on the isolated Profile15 baseline (#246, `379bdfb`).
It does not import Nyx R24, telemetry, or change either legacy firmware pin.
The existing V4 path is still the default Profile15 asset. Fixed128 remains
an explicit, separate Profile15 selector with its own final path, temporary
path and digest; management version and report ABI stay unchanged.

The Fixed128 runtime is 2 MiB, pinned to Skrillex `cb07058` and SHA-256
`2d12fcc95237fa0367f076b502cf586d37bd3f64de3abd12465e0f2f9802a077`.
This stack preserves trial hold and checked-power requirements. Both ARM
builds and the old default, Profile7 and Profile14 qualification jobs
must pass together. A build or host test does not qualify deployment,
reset recovery, or execution on a physical Switch.
