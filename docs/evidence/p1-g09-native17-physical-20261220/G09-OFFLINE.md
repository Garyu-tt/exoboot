# G09 qualification inputs before physical execution

The [Skrillex change](https://github.com/Garyu-tt/skrillex/commit/c84b347c01184a3dbbba8d80ca5927938fd53df8)
fixes the previous guest stop. A fresh diagnostic is necessary to
test whether a stock client can proceed to a visible first window.
[The G08 archive](../p1-g08-native16-physical-20261220/G08-CLOSED-1849.md)
closes with Xorg ready and xdpyinfo successful. The old run is over.

## Local checks on 20 December 2026

* [Source inventory](preparation.sha256) (45 files) SHA-256
  `204d09cc174650488aa1bc428b32526fa1827d01179960fbf53108d71b6f660f`. The [control suite](G09-CONTROLS.md)
  passed 68 offline tests in each of two interpreter modes. A separate
  run with the three required historical inputs passed all 71 cases.
  The nine regenerated files matched the size and SHA-256 inventory.
* The stock libXfont2 mask has 993 foreground pixels, 552 in the new
  identifier. Mask SHA-256
  `94e2330f065c4018520b360b7ec29ea3c8403eeab6a6eb8d0c4f6639a8129d8e`.
  The coordinate tests passed all 12 cases with the original G01 capture
  and current host geometry code. The [reader](G09-PROOFS.md) passed 39
  tests with coordinates. These checks do not infer a live panel transform.
* The previous HTTP proof matched the pinned snapshot, request receipt,
  identity, start record, six terminal file seals and repeated end records.
  The [closure](../p1-g08-native16-physical-20261220/g08-closure.json) was independently
  checked against the Switch at 19:09:36 UTC. The boot ID was unchanged,
  the previous runner, supervisor and sampler absent. Its bounded read-only
  HTTP service was still present. The old launcher, argv, serial, runner,
  sampler data and completion SHA-256 matched the retained evidence.
  Free memory outside CMA was 1,978,532 KiB with zero swap. Both new
  directories were absent. This reading expires before staging.
* The unfilled reader contract requires new build and launcher hashes.
  No prior diagnostic receipt can substitute for the six new physical
  instruction checks. No change to the original G02 initramfs, Ubuntu
  root or display path is part of this preparation.
