# R23 - operation layout and transport split

Archive attribute repair now uses three explicitly positioned status, current
operation and result panels. Long paths are bounded; the return code and error
counts are reported without replacing the success/error summary. Storage
operation callbacks are retained. The sidebar name Remote is shortened for fit.
The brand subtitle says firmware rather than claiming UEFI compliance.

EXR receive submission and polling are separate functions. The existing
synchronous session uses those functions; no automatic command service is
enabled, and the EP0/controller operations still require latency measurement.
No HOS or L4T handoff changes. No new remote privileges.

Build passes: Nyx 497317 bytes (+760 from R22), SHA256
73324e741c02452e05457c598caa93461cb0db510a9af4f8e996cd1672f8bb57.
Payload unchanged. Geometry and route source checks pass. Physical display,
archive operation, automatic WinUSB binding and guest-independent management
remain unverified. R20 recovery remains available.
