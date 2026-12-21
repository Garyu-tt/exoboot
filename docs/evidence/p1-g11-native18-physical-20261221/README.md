# G11 on Hoag with Native18

G11 began on the same Switch Lite at 2026-12-21 06:31:32 UTC. This entry
records admission and process identity. Guest graphics require later evidence.

[The preceding run](../p1-g10-native18-physical-20261221/) reached a working
X server and an authenticated display query. Its capture request missed
the first resource update. The scanout was disabled later. That sequence
does not identify the reason for the disable.

## What changes in this run

The RAM diagnostic starts Xorg with `-s 0 -dpms` and allows 900 guest seconds
for xmessage. The client probe and server binaries, guest kernel, initial
archive, read-only root and Native18 runtime are unchanged. The presenter
keeps `--gpu-output=720x1280:0:wide-y` and the guest keeps 1280 by 720.
The earlier [console measurement](../p1-g10-native18-physical-20261221/handheld/console/)
applies to console text only.

The validator requires a real prompt and the guest GPU readiness marker
before the first diagnostic. It distinguishes delivery from execution.
After server readiness, it requires the authenticated display query and an
independent sample at the same producer boundary, including the last
resource producer. The one-shot request targets the first subsequent
resource presentation. Cursor activity is checked separately. A missed
first resource disqualifies the capture. A captured resource can contain
a partial draw. [The marker check](coordinates/READBACK.md) and a physical
photograph are separate requirements. No host-generated image substitutes
for a guest frame. These diagnostics cannot establish a Plasma session,
a renderer or accelerated guest 3D.

## Physical admission

The preceding [closure](../p1-g10-native18-physical-20261221/g10-closure.json)
ended at 06:10:37 UTC. The device confirmed its three terminal file hashes
again at 06:27:02 UTC. Admission verified the launcher and its inputs.
Final free memory outside CMA was 1,941,576 KiB for a 1,777,664 KiB floor.
The runner was observed at 06:32:41 UTC under supervisor 9027. Runner
10716 started at tick 28750835. The sampler was 10723. The 779 command
bytes matched the live process.

| Item | SHA-256 |
| --- | --- |
| Native18 | `9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015` |
| Launcher | `ca5d8113ec422a4b31aa226d7ec2e5acc1373166fd3e1b153f849669bf0bc664` |
| Command bytes | `e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264` |
| Runner start record | `5d70580eeaa8084555e14efdab7f152268210246790762e5735d535c0ea1a28f` |
| Previous closure | `dd4356291410fbfe40e85fe70690b7fae478cf67e5d32f99331e4d57efeba628` |
| Boundary | `ad3f18ffefc2b9bbe6f7d8840d0cc429ef1a0571a134f3e445fcbcb5397cfac8` |
| Release list | `a563a59b3e8a7a296daac824dbcad1175f69d65f7e47ca4f3ccc54bc9883947f` |
| Observer | `668d6505347a2dc53bdfe00ae6d9be37d4e4d26980d940da56731ae061be9ea2` |

## Reproduce the offline tests

Use a separate working directory on Linux. Set `EXOBOOT_ROOT` to this
checkout and `G11_CPIO`, `G11_MUSL`, `G11_BUSYBOX`, `G11_XFONT` and
`G11_READER` to the verified diagnostic archive, guest loader, guest
BusyBox, original font library and S34 HTTP reader. Use absolute paths.
For the archived regressions, point `G01_SAMPLE` and `G02_SAMPLE` at their
verified sample directories and `G03_HELP_PREFIX` at the archived serial
prefix ending after the help probe. These private fixtures stay local.
Omitting `--with-archives` skips the archive-dependent cases.
Run from this directory. The working directory for fixtures must exist
outside the checkout. The tests use temporary synthetic observations.

```sh
sha256sum -c release.sha256
(cd observer && sha256sum -c SHA256SUMS)
evidence="$EXOBOOT_ROOT/docs/evidence"
scratch=$(mktemp -d)
python3 -B test_g11_suite.py --with-archives
python3 -B exercise_g11_reader.py --controls . --evidence "$evidence" --workdir "$scratch" --with-coordinates
python3 -B exercise_g11_closed.py --source . --evidence "$evidence" --fixtures . --workdir "$scratch"
```

All 81 control, 46 reader and 32 closure checks passed separately with
`-B` and `-BO`. The 47-file source list covers the frozen control and
reader suite, including geometry. The launcher, boundary and observer
are separately pinned above. The observer depends on private predecessor
state. Live one-use files are retained privately. Do not replay a launch,
a delivery or a capture from this historical record.
