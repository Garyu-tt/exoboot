# G03 capture collection and offline tests

`collect_g03_capture.py` reads an already published G03 capture over USB HTTP. It has no signalling, FIFO, serial or guest input path. It pins the existing Exoboot `tools/p1/observe_s34_http.py` by SHA-256 and uses its range checks, 60-second deadline, fixed run identity and exclusive local writes.

## Evidence scope

The captured run has PID 24731, start tick 16894479, UTC start 2026-12-19T21:35:29Z and boot ID 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6. Identity files and the five capture files are read twice. The append-only logs are bounded prefixes taken once. Stored identity cannot establish current process liveness. Keep the independent live owner observation and the producer reading from immediately before client dispatch.

The G02 guest markers belong to the unchanged initramfs. The collector requires the driver observation, pass and end records, guest prompt, readiness begin, original Xorg file seal, successful help status, readiness completion, server dispatch, a complete ready status block and authenticated client dispatch in order. Complete LF records are required. The client marker confirms successful `xdpyinfo` and dispatch of the `xmessage` supervisor. Execution and visibility of the window still require separate evidence.

The presenter check follows Native11 clear, cursor and resource frame counters. It verifies the recorded baseline, a subsequent resource frame **before** the capture request, and the first scanout or flush following that request. It checks readback, resource ID, import texture and crop bounds, producer/consumer values, monotonic timestamp order, matching completion, PPM header, size and nonuniform pixels. G01's archived PPM is rejected as a G03 capture. The collector records its own PPM hash. Native11 metadata contains no source pixel digest. Independent content review, a same-frame panel observation and guest renderer evidence remain separate.

## USB HTTP mapping

Keep the current six input paths `runner-pid`, `runner-start.stat`, `start.utc`, `host-boot-id`, `runner.log`, `serial.log`. The table specifies the only five additional names read by this tool. Resolve sources against `/run/p0/p1-stock-gpu-g03-01/sample-g03`. Check the published regular files and their canonical parents before exposing them. Never expose a directory, partial capture, process command line, guest authentication files or raw Xorg diagnostics.

| HTTP basename | Relative source |
| --- | --- |
| `frame.json` | `capture-01/frame.json` |
| `frame.ppm` | `capture-01/frame.ppm` |
| `capture-request.txt` | `capture-request-01/request.txt` |
| `capture-status.txt` | `capture-request-01/signal-status.txt` |
| `preclient-producer.txt` | `capture-request-01/preclient-producer.txt` |

After a complete presenter publication and verification of the mapping, use a fresh, private output directory under an existing parent. Run from the collector directory with `G03_READER` pointing to the pinned reader and `G03_OUT` set to the new directory.

```sh
python3 -B collect_g03_capture.py --reader "$G03_READER" --output "$G03_OUT"
```

Keep all raw inputs and `requests.json` private, including on failure. The export `capture-evidence.tgz` contains only the five validated files above and `receipt.json`. Its receipt includes the checked marker lines and hashes of private source material. Check `archive.sha256` and review the frame before sharing. A collection failure gives no authorization to repeat a guest action or send another capture request.

## Offline verification

Run from the collector directory. The test discovers the sealed reader in an enclosing Exoboot checkout or accepts `G03_READER`. With the optional archived samples available, point `P0` to the existing laptop p0 directory.

```sh
G01_SAMPLE="$P0/p1-g01-final-2645-01/verified/sample-g01" \
G02_SAMPLE="$P0/p1-g02-prep-2645-01/g02-closed-http-evidence-20261219" \
python3 -B -m unittest -v test_collect_g03_capture
```

All 19 tests passed on Windows Python 3.14.5 and WSL Python 3.14.4 with both saved samples. The test endpoint is an in-memory responder. Without the samples, two archive checks skip. The archived G01 frame passed the generic validator at frame 291, resource count 289, with SHA-256 `7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80`. Closed G02 failed G03 validation as expected. The positive G03 fixture is synthetic. No live G03 capture was used in these tests.
