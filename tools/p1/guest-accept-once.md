# One bounded guest acceptance delivery

`guest-accept-once.sh` sends one small diagnostic line to an already-running,
identity-pinned runner after the operator has observed its guest shell prompt.
It does not start a runner, interpret the response, or claim guest acceptance.

The original five-argument interface remains the default:

```sh
/p0/busybox sh guest-accept-once.sh \
  "$sample" "$runtime" "$runtime_sha256" "$nonce_hex32" "$observed_bytes"
```

In this mode `/proc/PID/exe` must point directly to the pinned runtime. This
works for both a static executable and an ordinarily launched dynamic ELF.
It deliberately refuses an explicit `ld-linux RUNTIME ...` launch.

For the explicit private dynamic-loader launch, append the separately pinned
loader path and hash and select the observed stock guest prompt:

```sh
P0_ACCEPT_PROMPT='skrillex-stock-gpu# ' /p0/busybox sh guest-accept-once.sh \
  "$sample" "$runtime" "$runtime_sha256" "$nonce_hex32" "$observed_bytes" \
  --private-loader "$loader" "$loader_sha256"
```

The other accepted prompts are `skrillex-p1# ` (default) and
`skrillex-alpine# `. The space after `#` is part of the observed prompt.
`observed_bytes` is the exact byte count through that prompt, including any
earlier UART bytes. Later append-only kernel output is allowed.

Private-loader mode requires all of the following from the real process:

- `/proc/PID/exe` names the canonical, hash-pinned loader and its device/inode.
- The runtime path is a canonical regular file with the expected SHA-256.
- `/proc/PID/maps` contains executable runtime mappings with that exact
  pathname and file device/inode. Deleted/replaced mappings are refused.
- The original NUL-delimited command line starts with the loader and selects
  that runtime after optional `--inhibit-cache` and `--library-path VALUE`.
  Either option order is allowed. Other loader options are refused. Exactly
  one `--serial-stdin` must occur among the runtime arguments.
- The full raw command line and the runtime mapping lines remain byte-identical
  throughout the attempt. Other mappings may change as the runner operates.

Both modes retain the PID, start time, boot ID, runner-pid file, live-process
check, FIFO inode, stdin binding, stdout/serial inode, finished-status check,
runtime hash and observed UART-prefix checks. The timed child repeats the
same identity checks after opening its FIFO descriptor and immediately before
the single write. It also checks the command-file hash. FIFO opening and
writing are inside the existing three-second timeout with one-second kill
grace. Command size remains below 512 bytes, UART capture is at most 16 MiB,
command-line capture at most 64 KiB and maps capture at most 1 MiB. There are no
automatic retries.

The shared `sample-N/acceptance-once` directory is created before preflight and
is never removed. All helper modes and older helper versions use that guard.
A refused or uncertain attempt must not be retried on the same sample, even
with a new nonce or a different loader mode.

## Evidence

`delivery.json` retains the v2 schema and explicitly sets
`guest_acknowledgement_claimed` to false. `process-identity.json` adds the
loader/runtime identity, raw command-line hash and runtime-mapping hash.
`identity.*.cmdline` preserves NUL-delimited argv; `.argv` is its readable
projection. Private-loader `.maps` files preserve bounded full snapshots and
`.runtime-maps` records the selected file mappings. `identity.sh` is the fixed
shared check implementation, generated inside the private attempt directory
and hash-checked before the child sources it.

These records establish which process and FIFO received the attempted line.
They do not attest every shared-library mapping or demonstrate a guest reply.
The operator must separately preserve and assess the later complete nonce,
`uname -m`, `uname -r`, arithmetic result `346`, closing nonce and shell prompt.

## Reproducible local controls

```sh
python3 tools/p1/test-guest-accept-once.py --out /absolute/new-test-directory
python3 tools/p1/test-guest-accept-once.py \
  --busybox /absolute/busybox --out /absolute/another-new-test-directory
```

The test needs a host C compiler with static libc support, Python 3, procfs,
and the host glibc ELF loader (override with `--loader` if necessary). Existing
compiled fixtures can be supplied with `--dynamic-fixture` and
`--static-fixture`. Each test output directory must be new.

The suite launches real local static and dynamic processes that only capture
input bytes; they never execute the delivered line. Forty cases cover direct
and private-loader delivery, guard reuse refusal, both loader-option orders,
prompt/UART bounds, wrong hashes and identities, and actual process argv,
mapping, file and descriptor changes after FIFO opening. A test multiplexer
only schedules those real changes; it does not fabricate procfs, hashes,
inodes or mapping evidence. Both blocked opening and blocked writing exercise
the real timeout. These are host transport controls, not physical-device,
guest execution or KDE results.
