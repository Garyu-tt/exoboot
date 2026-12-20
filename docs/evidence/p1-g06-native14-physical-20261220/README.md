# Native14 graphics diagnostic with the 1280 MiB layout

[Physical start at 04:50 UTC](G06-START-0450.md) records the first
verified Ubuntu boot prefix, process identity and staged controls.
[First prompt at 05:42 UTC](G06-DRIVER-0542.md) records the successful
module probes, DRM connector and render node, and subsequent readiness delivery.

G05 [ended before guest start](../p1-g05-native13-physical-20261220/G05-ADMISSION.md).
This separate admission uses the installed layout on the same Switch boot.
The [launcher](G06-LAUNCHER.md) preserves the earlier 440 MiB of allowances
and adds 16 MiB. The reduction in requested guest RAM is 256 MiB. The new
admission threshold is 1,777,664 KiB, with free CMA excluded. The earlier
attempt is retained in RAM. The loader still uses the original Ubuntu
6.8.0-151 kernel, the same G02 diagnostic CPIO and the same disk read-only
with no overlay. This is the Xorg experiment. Starting a stock desktop
through the original expanded initrd is a later experiment.

## Offline validation

The launch and snapshot suites passed 25 tests. The sender and frame
collector passed another 62, including the private G01, G02 and G03
inputs. The separate panel analyzer passed nine tests using the original
font and G01 capture. All lab test inputs stay private. The environment
variables point to the following files and directories.

| Variable | Required input |
| --- | --- |
| G06_CPIO | Original G02 CPIO, SHA-256 `4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3` |
| G06_BUSYBOX, G06_MUSL | AMD64 guest diagnostic BusyBox and musl loader |
| G06_READER | Exoboot tools/p1/observe_s34_http.py |
| G06_PAYLOAD_DIR | Fresh destination of make_g06.py |
| G06_PROOF | Private G04 terminal snapshot directory |
| G01_SAMPLE, G02_SAMPLE, G03_HELP_PREFIX | Prior frame directory, closed partial sample and original help prefix |
| P1_ROOT, P1_XFONT | Root of the G01 and Ubuntu ELF archives, original libXfont2 |

```sh
python3 -B make_g06.py "$G06_CPIO" "$G06_PAYLOAD_DIR"
python3 -B -m unittest -v test_g06 test_g06_sender test_collect_g06_capture \
  test_g06_controls test_g06_isolation test_launcher test_g06_proofs
python3 -IB prepare_panel.py "$FRESH_ANALYZER"
(cd "$FRESH_ANALYZER" && python3 -B -m unittest -v test_panel_geometry)
```

## Owner and one-shot controls

[Prefix checks](G06-PROOFS.md) require the fresh physical runner, supervisor,
start time, boot ID, start ticks, executable and launcher hashes, and the
verified USB service on port 26414. The G06 data and the earlier G04/G05
proofs have separate roles. The sender uses a new nonce and RAM path.
The input archive, module discovery and original guest programs stay intact.
Only the verified diagnostic scripts are adapted in guest RAM.

```sh
python3 -B make_g06_sender.py "$G06_CPIO" "$PRIVATE/g06-send-once.sh" \
  --pid "$PID" --parent "$SUPERVISOR" --tick "$START_TICK" --utc "$START_UTC" \
  --runtime "$RUNTIME_SHA" --launcher "$LAUNCHER_SHA" --argv "$ARGV_SHA"
python3 -B g06_binding.py --pins "$OBSERVED" --output "$PRIVATE/bound"
```

| Phase | Bytes including LF | SHA-256 |
| --- | ---: | --- |
| readiness | 785 | b537c896bb290bd3b2d07b0f86fc339a146e5399dbec3b6f5c3559c704ce8714 |
| xsetup | 795 | b9265be49e0c6d1ad7e414bccdcdaa100c02d6e71ea63328a47819e20239c134 |
| xorg-start | 650 | be346595941f89ba56665a342288de4c0a7ace70d52947cbea3069d71f4699cb |
| status | 420 | c60335a66be7f1766d654d81f137f0a67f5382f6f559676a2d64d4f1d2740ecd |
| clients | 576 | 18385348211ef95e20bb224fe30298014c2ceebbef9457f98f8032fe67e82cbe |

Each phase requires the current guest prompt and an independently sealed
prefix. After a matching ready response, record the producer immediately
before dispatching the clients. The single capture request requires the
actual authenticated client marker, a later resource frame and that
baseline. Publish only the five sealed files after presenter completion.
Keep all six original publication lines. No reserved phase may be retried.

```sh
python3 -B collect_g06_capture.py --pins "$PRIVATE/bound/binding.json" \
  --reader "$G06_READER" --publication "$SIX_LINES" --output "$FRESH_PRIVATE_OUTPUT"
```

The [source coordinate check](coordinates/README.md) tests the two possible
texture row orders, exact visible crop and handedness through P6 readback.
The stock font produces 972 ink pixels for the G06 Xmessage marker.
A panel result requires a photograph of the same visible window as the
authenticated capture. No guest renderer or acceleration inference can
be made from the host renderer alone.
