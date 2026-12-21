# Reproducing the G10 control and evidence tests

Use the G10 sources, templates, payload inventory and these regression files in the same directory. Check preparation.sha256 and the reader source contract first. Keep LF line endings. Use Python 3.10+ on Linux AMD64 and an executable temporary directory. EXOBOOT_ROOT points to the local public checkout. The tests use separately pinned sources in the public G03, G04 and G09 evidence directories. By default the tests require no prior delivery, live service or physical snapshot.

## Synthetic reader

~~~sh
export EXOBOOT_ROOT
python3 -B exercise_g10_reader.py --controls . --evidence "$EXOBOOT_ROOT/docs/evidence"
python3 -B -O exercise_g10_reader.py --controls . --evidence "$EXOBOOT_ROOT/docs/evidence"
~~~

The test freezes all twelve sources into a temporary directory with synthetic observer, binary and launcher hashes. All 36 reader checks must pass. They cover ordering through READY, echoed inputs, manifests, authenticated client dispatch, a separate resource boundary, capture evidence and publication. Replayed status, mismatched clocks and owner pins, mixed mode rows, mutated receipts and inconsistent runtime or cache records must fail. The synthetic client echo and help stream have test-only hashes. The reader does not authenticate a real launch or physical frame.

The optional --with-coordinates path adds three checks when the matching G10 coordinates/interval_fixture_check.py and its separately verified prerequisites are present. That option is outside the 36 checks.

## Controls and publication

Set the following four environment variables to absolute regular files with the exact SHA-256 values below. The CPIO is the unmodified G02 image. The test tools target AMD64.

| Input | SHA-256 |
| --- | --- |
| G10_CPIO | 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 |
| G10_BUSYBOX | 3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b |
| G10_MUSL | cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647 |
| G10_READER | 3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6 |

~~~sh
export EXOBOOT_ROOT G10_CPIO G10_BUSYBOX G10_MUSL G10_READER
python3 -B test_g10_suite.py
python3 -B -O test_g10_suite.py
~~~

Run the suite entry point so the four pins, disposable payloads and pinned BusyBox shim are set before loading the individual tests. The harness regenerates all nine outputs from the original CPIO and requires the complete inventory in payloads.json, SHA-256 9d7216ab239a16e97d4937d6ceb03c85b45fc84dc3fa378863900b293a8a0115. It checks lengths including LF of 785, 795, 650, 420 and 576 bytes for readiness, setup, start, status and clients.

The suite discovers 77 checks. By default 74 run and three archive-only checks are excluded. The inherited 68 cover the original script seals, guest phases, parser, controls, collection, status and isolation. Six additional checks cover the G10 virtual presenter. They include exact view and open records, source flags independent of flip_y, valid nonzero crop origins, wrong metadata types, the previous schema, and refusals at the request and export guards. A syntactically valid synthetic sample can pass receipt verification without proving visual content.

The suite evaluates actual AMD64 BusyBox ash and applets on isolated fixtures. It substitutes temporary roots and synthetic procfs data, replaces signal delivery with a local record, checks shell syntax and uses an in-memory HTTP fixture. It blocks socket connections and name resolution. The host shell tests model file modes where DrvFS lacks Linux metadata. No observer, operating-system launch, real signal, guest X server, physical panel or ARM64 binary is exercised. The checks cannot establish visible xmessage content, panel orientation, GPU acceleration or a desktop session.

## Three optional archive checks

Use independent read-only inputs from the G01 sample directory, the G02
closed HTTP archive directory and the original G03 help serial prefix file.

~~~sh
export G01_SAMPLE G02_SAMPLE G03_HELP_PREFIX
python3 -B test_g10_suite.py --with-archives
python3 -BO test_g10_suite.py --with-archives
~~~

Both modes require all 77 checks to pass without skips. The G01-only test
uses the original parser functions from the pinned G04 source for the old
90° receipt. It requires the known PPM digest, frame 291 and resource frame
289, then verifies rejection by the live G10 metadata parser and by the
full collection validator. The G10 parser itself has no compatibility mode.
