# Physical S28: dynamic x86-64 userspace

**PASS for this bounded milestone.** The same physical Switch Lite and ARM64 host
that ran accepted S27 executed the dynamic musl probe, passed all five checks,
and answered a fresh interactive shell challenge. S27 and the SD/boot slots were
not replaced. This result is not full P1, distribution/package-manager, network,
guest display or hardware-GPU acceptance.

The retained S27 kernel is diagnostic. Final P1 acceptance requires the original
distribution kernel and stock packages; see the [architecture contract](../../../P1-ARCHITECTURE-CONTRACT.md).

## Exact inputs

| Input | SHA-256 |
|---|---|
| AArch64 Skrillex runtime, 927,016 B | `54395c0f5c77aab58a79b5ce78469c0a36fa1105f54ec58b58a757a480690c23` |
| Unchanged S27 guest kernel, 1,168,384 B | `5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7` |
| Dynamic userspace initramfs, 587,187 B | `c508233d6ca2400c98e4a61b8cae39463b35d4a9a6b1ff3ae8e39ea99c517940` |
| Final physical archive, 95,284 B | `ff621b93fdc5ba9ebe9903afe42013fc9de1c7406b79a4a95b7a468ed61abc72` |

The runtime uses local source `e190f7f2cedbf06c43a895f79d34b0782e6572fd`,
published as `afbc8b16492fb246df4ab2256df18088cea60a36` in
[Skrillex #1683](https://github.com/Garyu-tt/skrillex/pull/1683), with identical
source tree `a41d2f7f965d1d812399661992ec1bc3cbbdec08`.
It fixes the stale supervisor page-fault guard on validated SYSRETQ. The original
S27 runtime and kernel remain separate preserved inputs.

## Observed results

The ELF is dynamic x86-64 (`ET_DYN`, interpreter
`/lib/ld-musl-x86_64.so.1`, needed `libc.so`). The actual guest output contains,
in order:

```text
P1:file-io PASS
P1:mmap-mprotect PASS
P1:fork-exec-wait PASS child_exit=37 child_value=526
P1:pthread-tls PASS workers=2 tls=71,23,41 values=76,130
P1:futex-wait-wake PASS awakened=1 returned=43
P1:SUITE PASS
P1:init probe-exit=0
```

The later shell challenge produced exactly one complete response for nonce
`8c151882bb674ebf9959d198323a023d`, including `x86_64`,
`6.12.117-skrillex-p0`, arithmetic `346` and a returned `skrillex-p1#` prompt.
The shell is the preserved static rescue BusyBox; the preceding five tests execute
the dynamic program. There is no SMP claim: the guest uses one virtual CPU.

Host boot ID was `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` throughout. The recorded
runner PID was 2168. Host uptime advanced from 18831.13 to 19431.16 seconds:
**600.03 seconds**, raw status **143**, consistent with the launcher's configured
host TERM timeout. This is not a guest clean-shutdown result.

The framebuffer capture contains all five pass lines and the later nonce
response. It is an exact read of the host framebuffer carrying real guest UART
text. Some earlier P0 text remains above the new output. The RGB PNG only decodes
channels and rotates the raw memory view; no optical panel photograph, guest DRM,
accelerated graphics or atomic scanout is claimed.

## Evidence and reproduction

- `sample-28-final.tgz` holds the 25 original files: full UART/runner logs,
  launch command, timing/status, live delivery receipt and prefix snapshots,
  raw framebuffer and its layout, and the exact launch script.
- `archive-index.json` records every file's size and hash.
- `serial.log` and `response.serial` are exact copies for direct inspection.
- `independent-review.json` records a second agent's archive, ELF, UART,
  identity/timing and pixel checks.
- `export-result.json` verifies the archive exported through the existing USB
  console queue without opening a second port.
- The launch script is also saved at `../launch28.sh`; it intentionally binds to
  this observed boot ID and refuses a pre-existing sample directory. A later
  authorized run must use a fresh directory and its own observed boot identity.
- Build the initramfs using `tools/p1/build-userspace-probe.py`; use the recorded
  exact Skrillex source/native build and the preserved S27 kernel. Verify all
  hashes before a bounded RAM-host trial. `tools/p1/guest-accept-once.sh` pins the
  observed prompt prefix and PID/starttime/FD identities, and does not retry an
  uncertain input delivery.

## Retained export failure and recovery

The first archive export helper generated an underscore in a queue filename.
The existing capture service rejected that filename before sending it and exited.
`failed-export-result.json` retains this attempt; the queued command was not
replayed. The helper now converts underscores in marker tags to hyphens for queue
filenames and validates the capture service's exact filename grammar before
publishing any command.

A fresh capture of the same single USB ACM device was started through the
authorized Desktop terminal. The first restart through the short-lived Yoda
terminal did not leave a capture process running; that empty attempt was retained.
The successful capture verified the unchanged host boot ID and archive hash
before export. No physical reboot occurred. The archive was then exported into a
fresh directory with a distinct command prefix and verified against its original
SHA-256. The old capture and failed export remain untouched.
