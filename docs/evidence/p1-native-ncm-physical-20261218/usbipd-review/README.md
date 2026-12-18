# Independent USBIP controls and saved physical evidence checks

[REVIEW.md](REVIEW.md) is the original source/control-flow review, with the
intermediate failure and exact final source snapshots retained. It is not
retroactively represented as a hardware test. Final source identities:

- Guard `3b935a7b7ab7bb106616d48d1d70ff26ef9461b2c7a05140f92fbad7a21c1491`.
- Capture `ef420c50a3ab976d079f577e66008a8dc9d5e8a9e34c59fcfe6ff9a9b08b4316`.
- Acceptance publisher `3195dfa20b4b4018cc7d25702f9f6bc211de267c546399edcc4d4a486735bb67`.

The exact helper transaction logic passes six mocked USBIP/clock controls;
the ACM restoration proof parser passes five separate controls. These use
real temporary evidence files and fake device/process calls, with no physical
I/O. [acceptance/](acceptance/) preserves 25 additional temporary-file controls
for the strict publisher introduced after physical attempt02's empty receipt.

`verify_saved_evidence.py` independently checks 93 artifact identities from
actual saved attempts01/02/03 and closed serial06/08/07/09. Its
`physical-transport-verification.json` records actual restored/retained states,
scoped GUID commands, unchanged USB inventories, real nonce/boot responses,
the empty failed acceptance and the final valid acceptance chain. Its hardware
invocation count is zero: physical actions were performed by the coordinator,
while this script only verifies their exported evidence.

The earlier `ncm-physical-verification.json` separately covers native ConfigFS
legacy recovery/fresh retention: 34 seal entries, unchanged inventories,
actual TTY/nonce and Windows proof. It must not be conflated with IP transport.

To reproduce the offline checks, copy this directory to a fresh scratch
location if retaining original result bytes is required, then run:

```sh
python3 -B review_controls.py
python3 -B capture_proof_controls.py
python3 -B acceptance/acceptance_controls.py
```

The saved-evidence verifier expects the sibling physical packets and runs as:

```sh
python3 -B docs/evidence/p1-native-ncm-physical-20261218/usbipd-review/verify_saved_evidence.py
```

No result here proves Linux/KDE or hardware acceleration. Source snapshots in
this review are evidence copies; current operational helpers remain owned by
the coordinator under `tools/p1/`.
