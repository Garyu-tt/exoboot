# Physical native VirGL qualification: GLES and desktop GL

On 2026-12-18 the physical Switch Lite completed real upstream VirGL command
execution through its existing native NVIDIA driver for **both OpenGL ES 3.2
and desktop OpenGL 4.6**. Both bounded runs exited 0. This qualifies the native
host renderer; it does not establish guest virtio-gpu, display presentation,
KWin or Plasma.

## Reused implementation and identities

The renderer is unmodified upstream virglrenderer 1.3.0, commit
`ca50e008863837e094747a69974dde3ae148aeaa`. The test compiles its unchanged
upstream encoder and supplies native EGLDevice context callbacks. No physical
GPU driver, guest kernel or guest Mesa source was modified.

| Artifact | SHA-256 |
| --- | --- |
| ARM64 add-on archive, 679,012 bytes | `e355bb470cd702502bb117bd907ab3a863da8310684180feda7bbe1c09d7013f` |
| Test source | `7a791c75cba06085c728a99e67701edd943f19556da279a5154cfa6d8fd890c3` |
| Test executable | `8616ba09cadd70ef6eea63ab9991dfeaa571342979a03c3dde5c114fd18fd19f` |
| Add-on manifest | `b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87` |
| Reused NVIDIA EGL manifest | `291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d` |
| Physical evidence archive, 123,862 bytes | `6b4c06e82c27af9f55e93ccaabb9b655fe2d9371e7ffbf68148438a2484c4177` |

Host boot ID remained `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, with AArch64
`4.9.140-l4t`. The preflight verified the previously qualified base manifest,
unchanged corrected firmware path and existing `gk20a` binding. The add-on was
transferred into a new RAM directory and its archive, executable and manifest
hashes matched the build. S27, the A slot and the SD configuration were not
replaced.

## Observed execution

| Measurement | GLES run | Desktop GL run |
| --- | --- | --- |
| Native driver version | OpenGL ES 3.2 NVIDIA 32.3.1 | 4.6.0 NVIDIA 32.3.1 |
| Renderer | NVIDIA Tegra X1 (rev B) (nvgpu)/integrated | Same |
| Process exit | 0 | 0 |
| Successful VirGL submissions / completed fences | 8 / 8 | 8 / 8 |
| Shader-drawn frames | 4 | 4 |
| Clear pixels per frame | 4,096 blue | 4,096 blue |
| Draw pixels per frame | 1,152 foreground + 2,944 background | Same |
| Unknown pixels / checked-patch mismatches | 0 / 0 | 0 / 0 |
| Renderer contexts created / destroyed | 3 / 3 | 3 / 3 |
| Capsets | 1:v1, 308 bytes; 2:v2, 1,408 bytes | Same sizes and versions |
| Advertised GLSL level | 430 | 460 |
| Advertised render targets / samples / max 2D texture | 8 / 8 / 16,384 | Same |
| Whole-process host-uptime interval | 0.32 seconds | 0.28 seconds |

Capability values are the captured renderer advertisements. Only the recorded
clear/draw/resource/context/fence workload was exercised; these advertisements
are not comprehensive API-conformance tests. Whole-process and per-frame times
include setup, completion and readback. They are not desktop frame rates.

The final results explicitly report `hardware_candidate:true`,
`software_test:false`, `guest_gpu_tested:false` and `presentation_tested:false`.
All loaded GL/NVIDIA paths are recorded. The separate software controls and
QEMU absence-of-hardware failure tests are in [the build packet](../virgl-probe/).

## Complete evidence and reproduction

[virgl-physical-01.tgz](virgl-physical-01.tgz) contains 71 regular files,
indexed in [archive-index.json](archive-index.json): exact source, unchanged
upstream encoder, manifest, launcher, licenses, preflight state, both raw
JSONL/stderr/status/uptime records, artifact hashes, before/after dmesg,
binary capsets, all eight command submissions and eight full pixel readbacks
for each API. [operator-summary.json](operator-summary.json) is a mechanical
summary of these records, not a replacement for the raw packet.

[independent-review.json](independent-review.json) checks all 71 members,
all 65,536 raw pixels against exact colors and an independently calculated
triangle mask, command/capset hashes, ordered fences, balanced contexts and the
pinned upstream encoder. It reports no pixel mismatch. The reviewer did not
rerun hardware or rebuild the renderer and preserves the same native-offscreen
scope.

[physical-console.serial](physical-console.serial) preserves the exact console
slice covering preflight, transfer verification, both launches and archiving.
[operator-commands.sh](operator-commands.sh) preserves those historical commands;
it is not an idempotent rerun script. [export-result.json](export-result.json)
records each single-use console read and verifies the full archive hash without
opening a second serial connection.

The initial GLES archive command used `tar -z`, which tried to execute an absent
`gzip` command through PATH. The resulting zero-byte file and console error are
retained. A separate archive used explicit `/p0/busybox tar` followed by
`/p0/busybox gzip`; rendering was not rerun or changed. The successful GLES
archive was completed before the desktop-GL trial.

Build and run with [host-virgl-probe.md](../../../../../tools/p1/host-virgl-probe.md),
using a fresh RAM directory, the recorded add-on and existing qualified EGL
runtime. Keep the internal timeout and the independent host bound, and record
the actual boot identity. Do not enable the software-test flag for hardware
acceptance. The next gate is the standard guest virtual-GPU protocol against
this native renderer, using the original distribution kernel and packages.
