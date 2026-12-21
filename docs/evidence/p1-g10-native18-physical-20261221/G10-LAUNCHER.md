# G10 Native18 launcher checks

This is an offline generator. Its public defaults leave all six release fields unset.
The preview exits with status 2 before inspecting any host state. No test starts
a supervisor, guest, server or observation loop.

## Inputs and changes from G09

Use the unmodified files in `p1-g09-native17-physical-20261220` alongside the
G10 evidence directory. The generator verifies each exact byte sequence.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| launch_stock_gpu_g09.sh | 30038 | `f29d1b6878dcbeec283fad6b6f62541078f9262f00894f080164f924051beb5b` |
| g09-native17-physical-pins.json | 3374 | `82e293b83c78e732f58d0a526fe29a3165ab2b40d140654ed6559fd01b1bc68d` |
| g09-closure.json | 5687 | `37d9f179c1bb887e1cc61c00b986ca185fef836c0eafd815e64e1af0eebaaae3` |

G09 completed 27 observations with five status replies, Xorg READY and an
authenticated client. It stopped at an unsupported instruction with raw status
3 and runner status 5. The new gate retains all G04 through G08 checks, including
the G05 memory refusal. It adds G09's terminal receipts, logs, launcher, build
contract, argv, identity records and runtime. The independently supplied G09
runner-start.stat seal covers 248 bytes with SHA-256
`82f1978939e357e75ad7b889252c17992ee7d26d2f84d9b771ec7bf863154d49`.
The generated guard requires absence of the old runner, supervisor and sampler.
It leaves the prior HTTP service alone. A later G10 binding must use port 26418,
the same boot, distinct fresh PIDs and ticks above 24789616, with a start after
2026-12-20T23:26:16Z.

Only two runner arguments change. The executable is
`/run/p0/p1-native18-physical-01/linux_direct16`. Output changes from
`--gpu-output=720x1280:90` to `--gpu-output=720x1280:0:wide-y`.
The 779-byte NUL vector hashes to
`e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264`.
The virtual 1280×720 view with Y inversion uses a 720×1280 producer at rotation
zero. These checks cover configuration and metadata. They establish neither
physical panel orientation nor guest 3D execution.

The G02 initramfs, kernel, read-only compressed root, installed1280 profile,
eight shared libraries and existing host limits stay unchanged. Both memory
gates require zero swap and at least 1,777,664 KiB free outside CMA. The ceilings
remain 24,000 wall seconds, 12 billion instructions and 1,650,000 calls.
Progress is recorded every 8 million instructions.

## Reviewed release

The reviewer supplies `g10-native18-physical-pins.json` and an independent
SHA-256 using `--contract` and `--contract-sha256`. Accept at most 8192 bytes
of ASCII JSON, with unique keys and exactly the following fields.

| Field | Required value |
| --- | --- |
| schema | `g10-native18-pins-v1` |
| source | `8725ef5df3d32e8d699586880e7f425cba21dd72` |
| tree | `4296242fe3615e7777b647e2127fdd730509a739` |
| builder | `b594cfb14e521227debcc96c226199a3a5ab37c4` |
| builder_sha256 | `318cd1469ab930877275d7c0ba66d6e4f527538c9971a24a4d9b558322f71209` |
| libraries_unchanged | Boolean true |
| runtime | Reviewed Native18 executable length in `bytes` and lowercase `sha256` |
| controls | Seven ordered entries matching `TESTS` |

The builder commit identifies the base. The additional digest identifies
the derived build script with the virtual presenter overlay. Both enter
`build-contract`. An independent build and receipt review must supply
`SOURCE`, `TREE`, `BUILDER`, `RUNTIME_BYTES`, `RUNTIME_SHA256` and
`PHYSICAL_SHA256` in a private copy. The generator cannot attest the history
of a binary or a test receipt from the digest alone.

Each control uses `name`, `run`, `binary`, `stdout`, `stderr` and integer
`status` zero. Every file record contains exactly `bytes` and `sha256`.
Keep the six G09 cases in order, then add `x64_imul_word_regression` in
`imul-word-01`. Its sole stdout line is
`x64 IMUL r16, r/m16 regression passed (reference + native)` with a final LF,
59 bytes and digest `399970fc019c40f2f8eec70c2c3e2570478cbe2477b4123e307b4d38ccc2e9cf`.
Every control requires empty stderr and fresh Native18 receipts, including any
byte-identical executable. Historical receipts remain in their own directories.

## Offline verification

Run in the assembled package on Linux with Python 3.10 or later. Set
`G10_BUSYBOX` and `G10_MUSL` to the approved AMD64 fixture paths.
The checks verify both hashes before using BusyBox to parse shell syntax
and evaluate only isolated argument, refusal, memory and synthetic
predecessor fragments. Keep the public generator unbound for these tests.

```sh
python3 -B make_launcher.py >/dev/null
python3 -B -m unittest -q test_launcher test_g10_package
```

Local results were 13 launcher and four package tests passed. The package
tests use the G10 controls, the independent G04-derived argv fixture and
four files under `coordinates/`. They verify the template, payload digests,
virtual-marker and readback interfaces without opening a font, frame or
private recording. The optional `G10_PAYLOAD_DIR` branch rehashes the original
payload files when independently available. Both Python modes also passed with all nine
files generated independently from the pinned G02 initramfs.
