# Virtual presenter metadata regression

This CPU-only test uses the real metadata `snprintf` and the real view,
open, import, capture, frame and completion `fprintf` statements. It
compiles the counter updates and option parser against synthetic scalar
fields. No image, framebuffer, display connection, renderer, guest, signal
or physical log is involved. Strings describing a capture are format
fixtures. They are never published as a capture or accepted as evidence.

## What is bound

[check_view.py](../check_view.py) reconstructs the separate presenter in a
temporary directory. Its required SHA-256 is
`cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc`.
The harness includes the original metadata formatting statement at lines
116–134. It excludes pixel handling and the PPM header formatter. The
reported byte counts are checked by dimension arithmetic only.

The [CLI review](../review_cli.py) supplies the three stock argv seals.
The test re-encodes all 30 arguments and checks each digest after changing
only argument 24 (zero-based). The 1,040-byte control is the historical
S36 proposal. G09 had a separate diagnostic argv.

| Output argument suffix | Stock argv bytes | Native | Guest | Rotation | flip_y |
|---|---:|---|---|---:|---:|
| `720x1280:0:wide` | 1,044 | 720×1280 | 1280×720 | 0 | 0 |
| `720x1280:0:wide-y` | 1,046 | 720×1280 | 1280×720 | 0 | 1 |

Both require the separate `hoag-virtual-v1` view row, a 1280×720 virtual
view, the `linear-full-nearest-crop` policy and schema
`p1-hoag-virtual-capture-v1`. The two options have identical native
dimensions and open records. The view and capture metadata must each
match the independently selected option. Neither option accepts the
90° control used by G09 or a native 1280×720 producer.

The test varies the host reflection and source flags independently.
**The capture JSON alone cannot identify source flags, format or texture
dimensions.** Every flags pair produces the same JSON and different import
records. Preserve a sealed import history and bind the current import by
resource ID and texture ID. A crop can have nonzero offsets. The fixture
uses the full 1280×720 texture or a crop at (57,38) in 1399×811. The
resource origin convention belongs to the source texture. Host reflection
belongs to the virtual view.

## Reproduce

Run from this directory on Linux with Python 3, patch, GCC, Clang, the
AArch64 cross compiler and QEMU user mode. Set `EXOBOOT_ROOT` and
`SKRILLEX_ROOT` to the public checkout paths for an isolated copy. The
published layout resolves the adjacent virtual checks directly.

```sh
sha256sum -c SHA256SUMS
nice -n 18 python3 -IB check_metadata.py
```

Each build covers 16 cases across two modes, two source flags, two crop
layouts and scanout or flush. The sequence has a clear, a resource,
an intervening cursor and one resource with the readback field set. It
exercises producer and consumer counters above 2³². Five invalid options
and 50 metadata controls per build must fail, including a coherent
historical schema with 90° rotation and no view row. The three builds
must produce the same digest in [results.txt](results.txt).

The oracle compares complete synthetic records byte for byte. It does
not parse arbitrary runner logs or attest decoding, actual readback,
presentation, frame content, optical orientation or performance.
