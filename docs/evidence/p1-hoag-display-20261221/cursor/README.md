# Cursor opacity at two independently testable boundaries

Synthetic CPU experiment. No guest or display is running in this test.
The installed system lacked libvirglrenderer. The two boundaries share
the exact same synthetic pixels. The renderer between them remains untested.

## Repeat

Linux x86-64, Python 3, GNU patch and GCC or Clang. Use sibling `skrillex`
and `exoboot` checkouts under `$WORK`. The control used Skrillex
`8725ef5df3d32e8d699586880e7f425cba21dd72` and Exoboot
`0ecc25119a97b5f25c8f9e5151cc39ea8b4df526`. SHA-256 checks precede
compilation. The runner patches only a temporary private copy of the
presenter, verifies the G10 source digest and extracts its format decision,
opacity expression and shaders. Only the two tested BGRA wire identifiers
are used. Other switch labels are compile-only sentinels.

```sh
set -eo pipefail
sha256sum -c SHA256SUMS
python3 -IB run.py --work "$WORK"
python3 -IB run.py --work "$WORK" --mesa | cmp expected.txt -
python3 -IB run.py --work "$WORK" --cc clang --mesa | cmp expected.txt -
```

The optional runs require Bubblewrap, the Linux GLVND runtime and Mesa
llvmpipe. They run in a separate network namespace with an empty /dev,
no display socket and no /proc or /sys. The runner sets one CPU at nice 19,
disables worker threads and disk shader caching, and requires the software
renderer in both contexts. Sandbox failure is fatal. No production binary
or production renderer admission check is modified.

## Results

* **Skrillex.** The real MMIO, split queues, GPU device and VirGL adapter
  receive a CREATE_2D, ATTACH and fenced TRANSFER_TO_HOST_2D. The external
  API is a recorder with a simulated completion callback. It checks all
  16,384 bytes of the attached iovec at transfer time, including a guest
  segment split at byte 8,191. Four full updates, two moves, two hides and
  resource reuse pass. Partial boxes and a one-byte-short backing cannot
  produce a reference in the recorder, even when the test API returns
  success. A failed fence fails the GPU operation. A deliberate single-byte
  write to simulated RAM after a full transfer changes the shadow seen on
  UPDATE. Capturing that later shadow would give the wrong reference.
  See `source/virtio_gpu.c` lines 271–291, 461–480, 702–744 and 779–795,
  and `tools/virgl/virtio_gpu_virgl.c` lines 98–121 and 242–256.
* **Storage control.** The exact staged BGRA bytes, with row order
  normalized, enter ordinary desktop GL RGBA8 storage. A GLES context
  imports an EGLImage and executes the extracted presenter shaders at
  64×64 texel centers. Both raw nearest and linear probes match all four
  channels at every texel. The input has 1,024 transparent black, 1,024
  opaque black, 1,024 premultiplied half-alpha and 1,024 opaque color pixels.
  The original X8 decision sets opacity to one and changes 2,048 alpha
  values. The actual blend over white and blue differs at those same 2,048
  positions from a reference that honors the synthetic fourth byte. The A8
  control has zero differences. No color key or inferred alpha is used.
  This reproduces a sufficient cause for an opaque rectangle **if** byte 3
  contains genuine alpha and reaches the sampler. X8 alone makes no such
  guarantee. This control does not emulate VirGL's format selection, RGB1
  sampling rules or a scaled output projection.

## Remaining physical evidence

Before any behavior change, establish the actual Linux cursor's provenance
and transfer history. Bind a full offset-zero 64×64, 256-byte-stride snapshot
to the resource generation, attachment and completed transfer. Discard on
errors, partial writes, possible GPU modification, replacement or uncertain
history. Compare the original bytes with a separate unblended unit-scale
sample of the actual imported cursor, before opacity forcing. Normalize
row and channel order once. Check coverage of zero, partial and full alpha,
and compare all four channels. Record counts only. Missing coverage or a
mismatch leaves alpha provenance unresolved. A separate controlled blend
and scaled projection test is still needed on the real VirGL and Tegra
path. No observation here establishes the contents of any real cursor.
