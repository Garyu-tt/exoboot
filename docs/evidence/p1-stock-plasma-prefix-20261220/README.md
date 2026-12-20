# S36 prefix and session compatibility

`check_prefix.py` reads a closed local bundle. Its only executable dependencies
are the hash-pinned public stock, session and renderer parsers. It reads the
public probe source as bytes only. No transport, terminal, login, executable
guest instructions or live interfaces are included.

## Local regression

Use Python 3.9+ from this directory. The default Exoboot evidence root is
`..`. The tests import the pinned public synthetic
BOOT36 fixture and make transient synthetic files below this directory.
The session is a software-renderer fixture. No archive or photograph is read.

```sh
sha256sum -c SHA256SUMS
nice -n 19 taskset -c 0 python3 -B -m unittest -v test_prefix
nice -n 19 taskset -c 0 python3 -OB -m unittest -q test_prefix
```

For an independently reviewed, private local bundle the check is

```sh
python3 -IB check_prefix.py "$BUNDLE" --link-sha256 "$LINK_SHA" \
  --receipt-sha256 "$RECEIPT_SHA" --evidence "$EXOBOOT_EVIDENCE"
```

Exit 0 means the supplied records agree. Exit 2 means hold. The checker
does not export transcript fragments, raw identities, nonces or environments.

## File contract

Use regular files with original bytes. Retain the two external pins separately.

| File | Meaning |
|---|---|
| `serial.log` | Byte zero through the LF of the single END marker, at most 16 MiB. Keep the original longer log separately. |
| `receipt.json` | Unmodified `p1-plasma-probe-v1` receipt, up to 8 KiB. Its pre-input byte count and hash refer to `prompt`. Its time window covers the probe alone. |
| `stock.json` | Exact successful `check_stock_boot.py prefix` stdout for `boot` and plan S36. |
| `session.json` | Exact successful `check_session.py future` stdout for the same receipt and transcript. |
| `link.json` | Independently sealed observation summary, up to 16 KiB, specified below. |

Both CLI outputs are recomputed from the same raw transcript and compared
byte for byte including the terminal LF. The current public guest probe
produces the core profile only. Extra client sections require a new profile.

## Exact link.json fields

* `schema` is `s36-prefix-v1`, `clock` is `CLOCK_MONOTONIC`. Use the same
  host clock throughout. `receipt_sha256`, `stock_sha256` and `session_sha256`
  seal the three original files. All digests are lowercase SHA-256.
* `boot`, `prompt`, `ready` and `reply` each contain exactly `state` equal to
  `LIVE`, `monotonic_ns`, `prefix_bytes`, `prefix_sha256` and `identity`.
  At each observation independently retain the identity of the original
  runner and serial file. The identical fields are `host_boot_id`, `host_pid`,
  `host_start_ticks`, `serial_dev`, `serial_ino`, `argv_nul_sha256` and
  `binary_sha256`. Serial inode fields refer to the original file, never a copy.
* `first_input_ns` records the first input after the root prompt. `integrity`
  contains `monotonic_ns`, `guest_boot_id`, `path` equal to the literal
  `/run/guest_probe.py`, `bytes` equal to 10683, `sha256` equal to
  `5d90f431bdc6854774a2016e2b3755bd6369a08f858055e4ea4bc8e4aeb34c6c`
  and `status` equal to integer zero. This interface expects an independent
  prior measurement. The checker never opens that guest path.
* `probe_exit_ns` is the host time of the separate exit-status observation.
  `probe_status` must be integer zero. Retain the original receipt time bounds.

The required strict observation order is

```text
boot < prompt < first_input_ns < integrity < ready
     < receipt.start_monotonic_ns < reply < probe_exit_ns < receipt.end_monotonic_ns
```

Prefix lengths satisfy `0 < boot ≤ prompt ≤ ready < reply = len(serial.log)`.
Equal lengths can reflect a quiet interval. Every hash covers the original
bytes from offset zero, before recognition of colour codes or CRLF.
`boot` and `prompt` must fit the stock parser's 2 MiB limit, match the
complete core and S36 command and MMIO sequence, and have no reported
deviations. Later service messages may be absent.

`prompt` ends exactly at the incomplete stock root shell prompt on
`skrillex-ubuntu` in `~`, `/root` or `/`, optionally preceded by one
automatic root login notice. The recognizer accepts SGR and bracketed-paste
mode sequences. Login-only, user, diagnostic and ambiguous prompts fail.
`ready` is the last independently measured prefix before the probe, after
the integrity record. The reply starts with a newline and the BEGIN marker.
Its guest boot ID must agree at the integrity measurement, BOOT and RECHECK.
Never infer the guest kernel UUID from the filesystem UUID.

## Limits

The passive early boot report has no guest boot ID. Prefix continuity,
absence of a recognized reboot and agreement of the later UUID observations
cannot authenticate a source, exclude a silent reset, establish a command ran,
or prove absence of unrecorded input or file replacement. The operator must
separately retain original ownership, binary and argv provenance, timestamps,
stage digest and status measurements. Do not invent times when observations
were simultaneous or missing. A different prompt or extra output needs
review. Keep all private source records out of publications.

This comparison does not establish a fresh COW, input delivery, active VT,
an application on the panel or guest acceleration. The unchanged receipt can
also be checked by `check_submits.py` with its own independently pinned
interval and two sufficiently separated inner samples. No submit inference
is made here.
