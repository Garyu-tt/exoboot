# Native16 G08 offline controls

These controls retain the original G02 driver identifier, marker protocol,
read-only disk and 9,015,808-byte CPIO. Only the diagnostic copies and
their manifest belong under /run/g08. The proposed installed1280 workload
uses 1,280 MiB without an overlay or guest networking. The five guest inputs
are independent, ASCII, one LF each and at most 800 bytes including the LF.
The public package stores seals only. No observation or executable identity
is filled in on behalf of a future operator.

| Fixed item | G08 contract |
| --- | --- |
| Readiness and Xorg nonce | 0089827e4f0246c00ce5bacbc849f45d |
| Original G02 driver fixture | fefe3f0326dd25d039414c1ab922d3ee |
| Sample | /run/p0/p1-stock-gpu-g08-01/sample-g08 |
| Runtime | /run/p0/p1-native16-physical-01/linux_direct16 |
| Read-only HTTP port | 26416 |
| Expected argv.nul | 773 bytes, SHA-256 0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8 |
| G07 terminal snapshot SHA-256 | 6c21b4b1a028c640317020a6df0661f84b757e604e8eb46ff4ab8ce6fac33281 |
| G07 end UTC | 2026-12-20T13:51:36Z |

The [G07 public closure](../p1-g07-native15-physical-20261220/g07-closure.json)
pins the terminal snapshot separately from the earlier incomplete stop.
The next start must be strictly later. Both runner and HTTP start ticks
must exceed 21,737,811, the later G07 server tick. The server cannot
precede its runner. G07 PIDs 31336, 32224, 32231 and 32286 join the
existing rejected IDs. The historical runtime, launcher, argv and
transaction nonce are excluded. The known boot UUID is still required.

## Input seals

| Phase | Bytes | SHA-256 |
| --- | ---: | --- |
| readiness | 785 | 02f70a03dc241c2436cfdd40891ec3c186082664c21b98686b9e51cfb69cefbf |
| xsetup | 795 | 8a45e5a5ceeac8f816ab25afa78308526e02d9d2f762d745d18dc1b4ed06c936 |
| xorg-start | 650 | c3a0877d960bbcff04dfe2488d0c34e2686ac833a299765a968e86371c16d531 |
| status | 420 | a8411587eaa0e63b76e634ebbf7c696d199f94394df315f69249500c33a4df60 |
| clients | 576 | ff86f48a3396d15b21f505cb95e0ed4de2d56e0622539573080c95a97e4f3bd0 |

The [payload inventory](payloads.json) also seals the two RAM scripts, the
independent manifest and the source diff. Its SHA-256 is
d6f243676e5ac7ddf8fca59153ecf0be770dd61f53910dfb501d903c4b760e67.
The generator verifies the complete original archive, trailer and diagnostic
manifest. It preserves the marker script. Setup pins the derived script and
path, with the prior nonce checked by the phase guard.

A fresh prompt and matching complete prefix remain prerequisites. The four
non-status phases use one-shot delivery records. Each status reservation
belongs to one observed prefix size. A reserved or failed delivery cannot
be retried on that prefix. Zero or more completed pending polls can precede
one and only one complete nonce-matching READY poll. An echo has no such
effect. The final status terminator must precede all six client manifest
checks. Any later pending, nested, repeated, incomplete or stale status
prevents acceptance. Neither a pending poll nor READY is evidence that a
client, frame, physical panel or desktop has been verified.

The null [binding template](binding.template.json) is deliberately refused.
The sender needs independently verified runner and supervisor identifiers,
ticks, UTC, runtime, launcher and argument seals. The capture binding also
needs the observed host boot and server identity. Rejecting older hashes
cannot establish that a new runtime or launcher is correct. The separate
launcher, observer and proof checks remain necessary. No active values or
rendered sender, capture or export scripts are included here.

## Offline reproduction

Use Linux AMD64, Python 3.9+ and LF source files in the same evidence tree
as the pinned G03 and G04 sources. Supply the following four environment
variables pointing to local files. The archive and binaries are excluded.

| Variable | Required SHA-256 |
| --- | --- |
| G08_CPIO | 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 |
| G08_BUSYBOX | 3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b |
| G08_MUSL | cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647 |
| G08_READER | 3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6 |

G08_READER points to tools/p1/observe_s34_http.py. The suite supplies a
synthetic in-memory endpoint, blocks Python connections and name resolution,
uses temporary files, and substitutes guest execution, procfs and signals
in the relevant fixtures. No historical private samples are needed.

~~~sh
python3 -B test_g08_suite.py
python3 -B -O test_g08_suite.py
~~~

There are 68 offline checks plus three explicitly excluded private archive
cases. The sender, capture guard and collector are checked together on
synthetic sequences with 0, 1, 2, 3 and 8 pending polls, a final ready poll,
and negative cases. The tests do not establish physical execution,
live ownership, observation continuity or a real capture.
