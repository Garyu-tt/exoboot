# Native15 G07 diagnostic guest controls

This package builds exact guest commands and checks the one-shot sender, capture request, export and collector offline. The diagnostic uses 1,280 MiB with the installed1280 memory layout, the original read-only disk, no overlay and the unmodified G02 CPIO. A physical start and every subsequent delivery require separate evidence. Generating files neither starts a guest nor sends any input.

| Binding | G07 value |
| --- | --- |
| New diagnostic nonce | `fe3dd288716143e2959dcc0cf85899e8` |
| Sample | /run/p0/p1-stock-gpu-g07-01/sample-g07 |
| Runtime | /run/p0/p1-native15-physical-01/linux_direct16 |
| Read-only service port | 26415 |
| Expected argv.nul | 773 bytes, SHA-256 5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312 |
| G06 terminal snapshot.json | 2026-12-20 07:22:48 UTC, SHA-256 7105253cde00488317078e77bf5ebcdb3c09abba5cfefa89fff2275ec9d810b0 |
| Original G02 CPIO | 9,015,808 bytes, SHA-256 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 |

The original G02 driver fixture identifier and marker protocol retain their original meaning. The new nonce belongs to the readiness and Xorg transaction. The xsetup command seals its RAM script under /run/g07 and the sender checks the nonce-bearing readiness record before that phase.

## Exact payloads

Each command includes one final LF and no other LF. All five are emitted independently by make_g07.py. The sender checks all five seals before rendering. The capture guards check the four fixed one-shot delivery records. Status reservations remain keyed to the exact observed prefix size. A later fresh status observation uses a new reservation. A failed or reserved attempt must never be repeated against the same prefix.

| Phase | Bytes | SHA-256 |
| --- | ---: | --- |
| readiness | 785 | 1bbf28a40c066b78db9e734385235ab0d151165ddd9224c2510c53113a20678f |
| xsetup | 795 | 1023009b76686a65c3fabddb6f03532c97f035bb7fbc7bb9b4a697472576a0f4 |
| xorg-start | 650 | db17a61c4ed6ee6a765841c1e6ce02a996dbde5db71abccfb6fe26727b76f516 |
| status | 420 | 748673ccd719b1dec3c7e7d2bc3674bd2ab7462dbfe822047d38f0e9cc1232fa |
| clients | 576 | d6bd2169b64e912fd005b4c030fa390f7f307d4f4bccaad444a6c7a263c8226d |

The original scripts and their original SHA256SUMS remain in the archive. The generator verifies the complete CPIO, the diagnostic trailer and the original manifest. It derives only two RAM scripts and a separate manifest, and reuses the original marker script unchanged. The output source.diff documents those limited changes. The public payloads.json records the expected lengths and SHA-256 digests. Regenerate the actual files from the original CPIO into a new private directory.

## Offline checks

Run from the evidence directory in the same source tree as the sealed G03 and G04 templates. Supply the original files under the variables below. Keep all private inputs and generated command files outside version control.

| Variable | Local file or directory |
| --- | --- |
| G07_CPIO | Original G02 diagnostic CPIO |
| G07_BUSYBOX | Guest AMD64 BusyBox, SHA-256 3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b |
| G07_MUSL | Guest AMD64 loader, SHA-256 cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647 |
| G07_PAYLOAD_DIR | Fresh generator destination |
| G07_READER | Exoboot tools/p1/observe_s34_http.py, SHA-256 3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6 |
| G01_SAMPLE | Archived frame sample directory |
| G02_SAMPLE | Closed partial sample directory |
| G03_HELP_PREFIX | Sealed historical help transcript |

~~~sh
python3 -B make_g07.py "$G07_CPIO" "$G07_PAYLOAD_DIR" > "$PRIVATE/generated.json"
cmp "$PRIVATE/generated.json" payloads.json
python3 -B -m unittest -v test_g07 test_g07_sender test_collect_g07_capture \
  test_g07_controls test_g07_isolation
~~~

The generator tests execute the pinned guest BusyBox for syntax, substitutions, checksums and manifest checks in temporary directories. The guest application commands are intercepted. The sender tests extract only the phase selection and test it with simulated records. The status command is checked independently against the pinned historical assignment with the new nonce. Capture tests replace signals, the process tree and service responses with local fixtures. Permission modeling for DrvFS is confined to the tests. The generated guards retain their original root ownership, mode and identity requirements.

## Binding and scope

The observed binding template has no default owner. The sender requires independently checked runtime, launcher and argv digests, runner and supervisor IDs, start ticks and UTC. The binding additionally requires the same host boot, server ID and ticks, and port 26415. It refuses known stale process IDs and earlier runtime, launcher and argument seals. Runner ticks must exceed 19509218 and UTC must be later than 2026-12-20T07:22:25Z. These guards supplement independent checks of the correct Native15 build, G07 launcher and live process ownership.

~~~sh
python3 -B make_g07_sender.py "$G07_CPIO" "$PRIVATE/g07-send-once.sh" \
  --pid "$PID" --parent "$SUPERVISOR" --tick "$START_TICK" --utc "$START_UTC" \
  --runtime "$RUNTIME_SHA" --launcher "$LAUNCHER_SHA" --argv "$ARGV_SHA"
python3 -B g07_binding.py --pins "$OBSERVED" --output "$PRIVATE/bound"
~~~

The generated sender requires the current exclusive prompt, a fresh prefix seal and the ordered phase check. A successful write establishes only that the input channel accepted bytes. Confirm the guest acknowledgement separately. After a ready status, record the producer immediately before dispatching clients. After an authenticated client marker, preserve an independent complete boundary and then a newer resource frame. The pre-client baseline alone cannot date that resource. Wait for presenter completion before exporting the five static artifacts. Preserve the six original publication lines for collector verification.

The read-only collector accepts the bound identity, the sealed reader, the publication records and a fresh private destination. Retain the publication option in an actual evidence collection. It rechecks both help streams, original ELF inventory, guest manifest records, client authentication, frame metadata, identity and stable artifacts. Neither the capture nor the host renderer independently proves physical panel visibility, Xmessage execution, guest acceleration or a working desktop.
