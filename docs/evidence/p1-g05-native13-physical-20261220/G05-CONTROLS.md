# Offline Native13 controls for G05

The guest reads the unchanged G02 CPIO (9015808 bytes, SHA-256 `4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3`). Its P1GPU fixture remains `fefe3f0326dd25d039414c1ab922d3ee`. The new diagnostic nonce is `01a2919ac856721f83df2f18f8c90e9c`. New RAM-only diagnostics live under `/run/g05`. The original guest result path, Xorg, authority, VT, GPU, input and geometry checks remain unchanged. The source diff only covers the same diagnostic adaptations exercised on G04, with the new directory and new `G05_XORG_SEALED` acknowledgement.

The hash-pinned prior scripts supply isolated parsing, sealing and presenter functions, three shell template fragments and test fixtures. The helper loader selects explicitly named definitions without old identities, run paths or entry points. The pinned earlier sender supplies the host ownership and writer guards. No prior delivery, live observation or rendered input file is used. Keep the two previous evidence directories at their original relative locations.

## Generate offline

Use a fresh private destination. Start with `binding.template.json` in private work space. Set all ten fields from the actual independently verified run. The same runner, tick, start time, three approved SHA-256 values and supervisor must be used for both renderers.

```sh
python3 -B make_g05.py "$G05_CPIO" "$PRIVATE/payload"
python3 -B make_g05_sender.py "$G05_CPIO" "$PRIVATE/g05-send-once.sh" \
  --pid "$PID" --parent "$SUPERVISOR" --tick "$START_TICK" --utc "$START_UTC" \
  --runtime "$RUNTIME_SHA" --launcher "$LAUNCHER_SHA" --argv "$ARGV_SHA"
python3 -B g05_binding.py --pins "$OBSERVED" --output "$PRIVATE/bound"
```

All paths must belong to this sample. The expected runtime is `/run/p0/p1-native13-physical-01/linux_direct16`. The sender and the bound request and export scripts refer to `/run/p0/p1-stock-gpu-g05-01`, with `sample-g05`, `guest-controls-01` and `live-http-01` as siblings. The existing restricted HTTP service must have its own verified PID, tick and port 26413 on the same recorded boot. Check the service and its endpoint independently. Start UTC must be later than 2026-12-20T03:45:22Z. The NUL-separated arguments have 769 bytes with SHA-256 `ec91876e23a370b66005be5fea7220d4fe96453581faf50b279c12d752653f20`. Only the runtime path differs from the earlier argument vector. RAM remains 1536 MiB.

| Fresh guest input | Bytes including LF | SHA-256 |
| --- | ---: | --- |
| readiness | 785 | `dd532abc8f9a73fc1d0abe6f8897c9a592fcb9bb9fa2c12988b8ac45d880ba69` |
| xsetup | 795 | `779ee475b41942d5b302dd77aeaaf9f5053c646ce43df498a628863fe9b35bce` |
| xorg-start | 650 | `fc8768246b3f798facea112f79c25426f626ffd9f225691407b5375308d9d7eb` |
| status | 420 | `d3b02891ab23982d5a8ddc32a797117cc4e8d543d03ac6c93723ae847743d435` |
| clients | 576 | `ca4eff8733f47ec9ac34745b4a2bf7c82a43bea367a3e524671cbfe2fdad729c` |

No input is automatic. Each delivery requires a fresh, exclusive empty prompt, its exact observed byte count and hash, the bounded observation time and an unconsumed reservation. A read-only status check after a prior complete unready block needs a new prompt. Preserve failures and partial attempts. No retry of a prior reservation is provided.

## Capture and review

The four one-shot delivery files are independently pinned. Record the producer before client dispatch. A request requires the authenticated client acknowledgement, a subsequent resource frame, an unused capture and the live signal owner. The request contract is the independently observed positive preclient producer and `ROOT_OBSERVED_XORG_CLIENT`. It reserves one attempt before a single SIGUSR2. Export accepts `COMPLETED_G05_ONLY` after completion and links only five files. Retain all six publication lines without a shell prompt. A prepared script or successful signal alone proves no image.

After successful publication only, the read-only collector can check the matching five digest lines and final acknowledgement against the verified records.

```sh
python3 -B collect_g05_capture.py --pins "$PRIVATE/bound/binding.json" \
  --reader "$G05_READER" --publication "$SIX_LINES" --output "$FRESH_PRIVATE_OUTPUT"
```

The allowlisted archive contains only the five artifacts and the receipt. Keep logs, ownership evidence and any partial attempt private. The receipt cannot prove physical panel visibility, client pixels, guest 3D or baseline timing.

For a separate G05 copy of the G03 `panel_geometry.py`, the sole content adjustment is line 17. Preserve both spaces before the nonce.

```python
XMSG = 'G02 original Ubuntu Xorg / virtio_gpu  01a2919ac856721f83df2f18f8c90e9c'
```

## Offline tests

Set `G05_CPIO`, `G05_BUSYBOX`, `G05_MUSL`, `G05_READER` and `G05_PAYLOAD_DIR` to the sealed G02 image, extracted original Alpine BusyBox, musl loader, pinned Exoboot `tools/p1/observe_s34_http.py` and newly generated payload directory respectively.

```sh
python3 -B -m unittest -v test_g05 test_g05_sender test_collect_g05_capture test_g05_controls test_g05_isolation
```

The offline cases use mock signals, logs, owner files, USB endpoint and HTTP responses. The shell fixtures compare private modes against the local test filesystem when DrvFS lacks Linux metadata. The real scripts always require root and mode 0700. Three historical comparisons require optional private G01, G02 and G03 inputs. These tests do not attest a physical run.
