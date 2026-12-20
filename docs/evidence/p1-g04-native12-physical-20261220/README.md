# Native12 G04 qualification controls

[G03 stopped in libLLVM](../p1-g03-native11-physical-20261219/G03-CLOSED-0035.md).
These offline generators prepare a separate attempt on the existing
Switch boot. Their tests do not establish that a new guest ran.

## Launch admission

The source is [Skrillex b07c558](https://github.com/Garyu-tt/skrillex/commit/b07c558d088ac2936671c63c0e446a9848264996).
The pinned G03 launcher is the reference for the guest image, kernel,
drivers, read-only disk, dense two-way cache, native graphics path,
display geometry, library checks and supervisor ownership.

`make_launcher.py` without a contract emits an inert preview. A live
render requires a separately reviewed JSON file and its SHA-256. It
requires the exact source, tree and builder, an audited runtime and
unchanged shared libraries. Verify both full-profile ARM64 controls
on the device before generating the contract. The launcher independently
checks the root-owned test executables and the exact status, stdout
and empty stderr of each run, as well as the six closed G03 files,
supervisor and runner identities, start tick, previous argv and source.
No previous sample needs to be repacked or exported.

At host time 00:57:57 UTC, read-only inspection 0040 verified ramfs
type 858458f6, both prior launcher and argv digests, absent prior
processes and unused G04 and Native12 paths. MemFree was 2551240 KiB
including 515072 KiB free CMA, SwapTotal 0. This left 12744 KiB above
the 1976 MiB threshold before new files. Capacity must be measured
again. No free CMA is counted toward admission.

The new opt-in ceilings are 12000000000 retired instructions,
1650000 calls and 24000 seconds. The 8M progress interval keeps about
the same number of records as G03 at its terminal count. The launcher
seals the exact 769-byte argv. The default cache and GPU diagnostics
remain unchanged. No boot time or performance gain is assumed.

## Guest diagnostics

`make_g04.py` admits only the pinned G02 cpio and its original diagnostic
manifest. It emits an offline byte reference, review diff and four
single-line guest commands. The new helper copies are confined to
guest RAM. They retain the original G02 nonce and acknowledgements.
The topology checks require the observed MMIO parent and its matching
VirtIO child. The Xorg path checks both the original and the RAM manifests,
the original help result, the read-only root and the active VT.
The Ubuntu executables, modules and initramfs are untouched.

`make_g04_sender.py` binds a host writer to the independently observed
PID, supervisor, tick, start time, argv, runtime and launcher hashes.
It keeps the prior boot, process, FIFO, input seal, recent uptime and
full serial digest checks. Use only after independent verification of
the exclusive operator, empty queue and host and guest ownership.
Each invocation is deliberate. No observer invokes a writer.

| Action | Required complete records in the matching live prefix |
| --- | --- |
| readiness | One P1GPU driver pass, one end and a real guest prompt |
| xsetup | Successful original Xorg help with both sizes and hashes and a complete readiness result |
| xorg-start | The preceding records and the RAM seal acknowledgement |
| status | Actual dispatch record, with any earlier status blocks complete and lacking READY |
| clients | A complete status block with its own matching READY inside |

Only status can be requested again after another complete status and
fresh prompt. An attempted delivery consumes its one-shot slot. A host
write or command echo cannot establish a guest result. A successful
authenticated client dispatch still needs a subsequent resource capture
and independent panel evidence.

## Offline tests

Set G04_CPIO to the sealed G02 initramfs and G04_BUSYBOX and G04_MUSL
to absolute paths to the original x86-64 BusyBox and musl loader extracted
from it. Run from this directory on a Linux host with temporary storage.

```sh
python3 -B -m unittest -v test_g04 test_launcher test_g04_sender
```

The tests use temporary directories, substitute physical process and
device facts, verify exact derived bytes and exercise negative paths.
They never start a guest, send input to a device or expose X11 secrets.
The [capture controls](G04-CAPTURE.md) bind the same four immutable
payloads to the physical run and its independent publication receipt.

## Physical snapshot checks

The [launch record](G04-START-0108.md) identifies the first G04 sample.
Set G04_EARLY to its private 01:09:41 directory and G03_CLOSED_SERIAL
to the final G03 serial.log for the offline regression tests. The
historical prompt is used only as a driver parser control. The G04
verifier checks both identity observations, input profile, sizes and
hashes, completed accounting samples and absence of a terminal record.
The optional first-prompt check requires the full ordered P1GPU record,
the connected output, advertised VirGL, render node and an empty prompt.
This result cannot authorize guest input by itself. Live process
identity, the queue, the FIFO and freshness need separate checks.

```sh
python3 -B -O -m unittest test_g04_prefix
python3 -IB verify_g04_prefix.py "$SNAPSHOT"
python3 -IB verify_g04_prefix.py "$FIRST_PROMPT" --first-prompt
```
