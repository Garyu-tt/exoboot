# G10 pre-launch qualification

The [G09 endpoint](../p1-g09-native17-physical-20261220/G09-CLOSED-2326.md)
is closed. The new [Native18 source](https://github.com/Garyu-tt/skrillex/commit/8725ef5df3d32e8d699586880e7f425cba21dd72)
supports the observed libXaw7 word IMUL. The [virtual projection](../p1-hoag-display-20261221/virtual/)
is a separate change. The prior physical geometry was consistent with a swapped
aspect ratio and the notch position favours the vertical correction. That
is a hypothesis. A real guest marker, a readback and a handheld photograph
with known physical orientation are still required.

## Fixed inputs

* The G09 terminal snapshot, 248-byte runner start record, six terminal
  files and repeated records match the retained observer evidence.
  At 23:44:34 UTC on December 20 the physical host still had the same
  boot identity. The old runner, supervisor and memory sampler were gone.
  The HTTP service remained. The previous launcher, arguments, serial,
  runner, memory log and completion digests matched. At that instant
  1,962,200 KiB were free outside CMA with zero swap. Both new directories
  were absent. This reading expires before staging.
* The original 9,015,808-byte G02 initramfs retains its P1GPU identifier.
  All nine [derived files](payloads.json) matched their independent
  hashes. The 1280 MiB installed profile keeps the kernel and disk
  read-only, guest networking disabled and no overlay. Readiness is
  conditional on the actual driver evidence and a complete prompt.
* The [launcher](G10-LAUNCHER.md) fixes the argument vector to 779 bytes,
  SHA-256 `e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264`.
  Its only argv changes from G09 are the Native18 path and
  `--gpu-output=720x1280:0:wide-y`. The physical EGL producer retains
  720×1280. The virtual projection presents a 1280×720 guest at 0°
  with flip_y=1. The relative change from the prior 90° is 270° clockwise.
  The system Ubuntu display configuration is untouched.
* The observer retained the G09 proof, request and closure hashes in
  its predecessor contract. The new observer SHA-256 is
  `880a1c3dbf1e413f36cff039b46edef21cd3f4f6fe9ee8c4ad480c1fdf0927ee`. Tests passed in both Python modes
  (14 each). Its serial marker matcher now includes G10. A synthetic
  identity linked to a test-only frozen reader accepted the matching
  observer contract and rejected ten individual mutations.

## Offline checks

| Scope | Measured result |
|---|---|
| Controls, BusyBox and three archives | 77/77 in normal and optimized Python |
| Reader with geometry integration | 39/39 in each Python mode |
| [Launch and package](G10-LAUNCHER.md) with the nine files | 17/17 in each Python mode |
| [Closure](G10-CLOSURE-CHECK.md) | 30/30 in each Python mode |
| [Pixel check](coordinates/README.md) and [receipt adapter](coordinates/READBACK.md) | 8/8 and 7/7 |
| Local staging and seven control-receipt checks on synthetic data | 8 accepted phases and 86 invalid receipts refused |

The original-format parser recognised G01 frame 291, resource frame 289.
The G10 parser separately rejected that original metadata. The tests
also check the old G02 partial archive and G03 help output. See
[validation](G10-VALIDATION.md) for private fixture requirements.

The proof reader remains unbound until independent launcher, runtime
and observer seals are available. The capture procedure needs authenticated
client evidence, a separate post-dispatch boundary, a newer resource and
a later resource for the one-shot readback. A static window may produce
too few flushes. A cursor, shutdown clear, delivery echo or supervisor
dispatch cannot establish a displayed message. Full-frame linear sampling
separates the marker digits in the synthetic tests. A nearest-filtered
subcrop can be ambiguous and must fail closed.

This package records offline checks. It supplies no live identity, terminal
result for G10, guest 3D result, launch permission or actual panel evidence.
