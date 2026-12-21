# Native17 G09 offline control sources

This package prepares a fresh installed1280 diagnostic with the original
9,015,808-byte G02 initramfs, read-only Ubuntu root, no overlay and no
guest network. The budget remains 12 billion instructions and 1,650,000
calls. No launcher, observer, new process identity, physical result or
guest payload is supplied. The checked source inventory is
[preparation.sha256](preparation.sha256).

* G09 transaction nonce `49bd56d30f5c4a7fa10b399bb32f6ee1`. The G02 identifier and marker
  script stay unchanged. Only derived RAM diagnostics use `/run/g09`.
* Sample `/run/p0/p1-stock-gpu-g09-01/sample-g09`, port 26417, runtime
  `/run/p0/p1-native17-physical-01/linux_direct16`, expected 773-byte argument digest
  `bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93`.
* [G08 closure](../p1-g08-native16-physical-20261220/g08-closure.json) SHA-256
  `eebd5b6c9db4eeba084c35efc8082ebbe54bc20a27f7de98e08b42230aadb9bb`. Terminal snapshot
  `e41d5c93b6088d584c81823519782626a4fcf53470979381a42caa14107afc16`. On the same boot require
  a start strictly after 2026-12-20T18:49:37Z and both ticks above 23062311.
  Reject previous owner PIDs, historical artifacts and transaction markers.

The [payload inventory](payloads.json) has SHA-256 `2a8720bf4e131d416de97df978c0c27a1e343eaa3d844c48106fe4204b91c7b4`.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| readiness.sh | 11479 | `f403bcad4d745ec897cc4effb1018dadcb907e6c083450084fe40f6a781b9e92` |
| xorg.sh | 15478 | `90d6c7d502f7a5671f4d2ae6193f7a34b93e670509288abfe2d3ba504b602112` |
| SHA256SUMS | 260 | `52dead043fca010b1d500f0fccb39ad45bcca6b8d9badc7bb2b4c45a3385c3ae` |
| source.diff | 6632 | `32cd5f790bd47b9e626245db88d6ec175090296dcbc92e9730f6165c38882cc2` |
| readiness.txt | 785 | `f5982c71a4298288091f726b526f27057a577bca7a14e81b92f4508209db88c3` |
| xsetup.txt | 795 | `1adce9a831bbe144a4c8de192e0aff3f9750b950ab0e70998a6f612a7a4b367d` |
| status.txt | 420 | `bb9e1feb9075e3a3e08321dd8858a848d454737341ee7571f82519a498426308` |
| xorg-start.txt | 650 | `cbda15d2ddaf08073cfedccdf9a06e15c44fbf3966ce93e0d4bc1cb4ec8a0757` |
| clients.txt | 576 | `a9e9c3a378402b8150fb43fcefef0fb52c0d305901565534715bd7fc6fd61a43` |

Readiness, setup, launch and clients each need an unused reservation.
Only one status poll can belong to a particular fresh prefix. A completed
pending poll may precede the single nonce-matched READY. An echo cannot
advance a phase. A fresh complete prefix and a new prompt remain required.
The null binding, root proof and reader templates are deliberately invalid.
Keep the independent observer, Native17 binary, launcher, verified start
identity and process evidence outside the source tree. Refusing stale
hashes cannot establish the provenance of newly supplied hashes.

## Offline checks

From the public evidence tree use Python 3.9+ with LF files.
Run `python3 -B -m unittest -q test_g09_package` for the four interface
tests. For the disposable reader fixtures see [G09-PROOFS.md](G09-PROOFS.md).
For the separate source geometry check see [coordinates](coordinates/README.md).
The BusyBox controls use `python3 -B test_g09_suite.py` and its `-O` variant
on Linux AMD64 with these independently sealed public source dependencies
and local fixtures. The 68 control checks exclude three archival cases.

| Input | SHA-256 |
| --- | --- |
| G09_CPIO | `4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3` |
| G09_BUSYBOX | `3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b` |
| G09_MUSL | `cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647` |
| G09_READER | `3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6` |

Only independently qualified inputs can support later evidence collection.
These templates cannot establish a client image, physical orientation,
rendering acceleration or a desktop session.
