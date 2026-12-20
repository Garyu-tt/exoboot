# G07 preparation for Native15

This directory contains public source, blank templates, digest records and
offline tests for a possible G07 graphics diagnostic. The checks expect the
same 1280 MiB installed layout as G06, an original read-only Ubuntu image
without an overlay, the 6.8.0-151 kernel and the 9,015,808-byte G02 diagnostic
initramfs. The guest budget is 12 billion instructions and 1,650,000 calls.

The bundle makes no claim of a physical G07 start or a successful Xorg
session. It contains no launcher, executable, live observer, populated
binding, log, guest command file, frame or photograph. Numeric test owners
are synthetic. Historical identifiers in the source support refusal checks.

## Interfaces

| Handoff | Required match |
| --- | --- |
| Host to diagnostic | The 773-byte argument vector must hash to 5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312. The runtime and launcher require their own independently checked digests. |
| [Control generation](G07-CONTROLS.md) to [proof reader](G07-PROOFS.md) | The same fresh process binding, fixed G07 paths, port 26415, command digests and diagnostic nonce apply throughout. All owner fields in the two templates start empty. |
| Guest to Xorg checks | Preserve the first prompt and readiness records. Check setup before dispatch. A decimal status line alone cannot confirm a display. |
| Clients to collection | Verify four ordered observations covering readiness, authenticated dispatch, a separate boundary and a later resource swap. Require the exact publication digest records for the five static files. |
| Collection to [coordinates](coordinates/README.md) | Verify the independently retained interval digest, canonical binding, complete validation digest, selected import and P6 digest before matching the unique 71-cell glyph mask. |

The full observation timeline requires an independently retained manifests
checkpoint. The transcript checks can still inspect a later complete
sequence when that short checkpoint is unavailable. The verified P6 is
a composed back-buffer readback. A physical panel verdict requires separate
evidence of the same visible marker. Host renderer information alone cannot
establish guest 3D acceleration or desktop readiness.

## Local reproduction

Use a Linux checkout with this directory next to the original G03 and
G04 evidence directories. Run from here with Python 3.9 or newer. Preserve
LF bytes. The fast package test also checks the pinned historical source
dependencies. Keep temporary data in a separate private location.

~~~sh
set -eu
export PYTHONDONTWRITEBYTECODE=1
unset G01_SAMPLE G02_SAMPLE G03_HELP_PREFIX G07_ARM_BUSYBOX P1_ROOT
export G07_READER="$(realpath ../../../tools/p1/observe_s34_http.py)"
sha256sum -c preparation.sha256
python3 -B -m unittest -v test_g07_package test_g07_reader test_g07_proofs \
  test_g07_client_interval test_collect_g07_capture
~~~

With G07_PAYLOAD_DIR unset the reader skips one additional check that
requires the exact generated client text. To include it and the eleven
isolated control tests, first generate the private inputs as described in
[G07-CONTROLS.md](G07-CONTROLS.md). Point G07_PAYLOAD_DIR to the generated
directory and repeat the suite above with test_g07_controls appended.
The original CPIO and AMD64 BusyBox are required for the separate
generator, sender and isolation suites. The coordinate tests use a C
compiler, the Skrillex headers and the original guest font library.

## Preparation checks

This assembly passed 82 local tests. The proof and collection suite used
the approved static G07 text. The coordinate check used the original
font library and verified presenter source. The interval interoperability
test used a synthetic two-colour fixture and required the marker search
to reject it. These tests performed no live observation or delivery.

| Suite | Passed | Optional historical checks skipped |
| --- | ---: | ---: |
| Public package interfaces | 4 | 0 |
| Proof reader, client interval and collection | 49 | 3 |
| Isolated collection guards | 11 | 0 |
| Source coordinates | 9 | 1 |
| Interval and marker interoperability | 1 | 0 |
| Prepared analyzer | 8 | 1 |

The historical G01 through G03 inputs were excluded. Separate CPIO-based
generator, sender and isolation suites were outside this assembly run.
The preparation manifest covers only the listed public files. Future
physical measurements and any reviewed launcher need their own records.
