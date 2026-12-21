# Native18 submission-counter build and local CPU controls

The original G10 process continues to use the 668,432-byte reference.
The separate diagnostic here has **668,504 bytes**. Its purpose is to
count GPU submissions during a possible later stock session. The two
[CPU controls](report.json) exercised no GPU and did not boot a desktop.
No package transfer, target execution or session authorization occurred.

## Package checks

The private build ran from 00:48:22 through 01:05:39 UTC on 21 December 2026.
Skrillex commit `8725ef5df3d32e8d699586880e7f425cba21dd72` and
the virtual display overlay remain the same as G10. The instrumented
builder is derived from d2bd6466c747e2fbc1e256562ed82cb1d83dcfba.
The two copies of the embedded source record agree on that builder.
The selected source files and their archive are unchanged. The optional
GPU submit definition is checked on the integrated runtime and both
native adapters.

| Measurement | SHA-256 |
| --- | --- |
| Instrumented ELF | `4f1531806a04e0a2cd56dfad93d109201e3395766741d12e496f16ca097ea057` |
| Manifest | `cd28d7814ee18c9711b41b7c7649f1791ed5a8efa3b1d1c4bd260d7615aa8776` |
| Archive | `0c43ed12e0424e6413fb455fa33368c158e9d1aa3b4a58cbf4ec112aad5e383c` |
| [Locally measured pins](pins10.json) | `b77750e77d643cdf1d80e6a0efd26c233176b181632d5dd14ce5eb747d67dcbc` |
| Private 25-case budget report | `e412d66171852d21ae1c387ee2fecd1816000f65fe4dfbc296199e3db982f7f5` |
| [Joint review](report.json) | `ca78d066e0e8cd732dcb817983e09a177f2486f944a482da7c7a235b3e84f220` |

[Preflight](verified.json) checked 161 commands with 322 streams and
46 expected nonzero outcomes. Eight library entries remained unchanged.
Of 15 objects, only nvgldemo_main.o and nvgldemo_win_egldevice.o differed
from the reference. Each changed one embedded source path. An independent
[replay](replay.json) reproduced both objects and the complete instrumented
ELF byte for byte. All 25 normalized budget cases agreed with the reference.
The private report checks timing field format before removing elapsed time.
Ten SHA-256 values and the executable size were also measured with
sha256sum and stat outside the pins generator.

## Fresh controls

[First](left.json) and [second](right.json) receipts come from separate
QEMU Cortex-A57 processes, separate 38,792,704-byte expanded copies of the
unchanged stock initrd and two new disk overlays. The run budget was
262,144 instructions, reached in 32 calls each. Accounting faults, disk
reads and disk writes were zero. Full runner digests differ. Normalized
logs match. The [candidate verifier](../README.md) checks both controls
against the original inputs and rejects shared evidence.

The proposed S36 vector is 1,046 bytes with 30 arguments, no network,
and `--gpu-output=720x1280:0:wide-y`. Its digest is
`5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f`.
It was never supplied to either CPU control. A physical review still
requires its own fresh resource, owner and display checks. The archived
JSON files contain only review records. Repeat package verification needs
the private build products and input files described in the parent directory.
