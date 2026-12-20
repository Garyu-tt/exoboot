# Offline package replay on 20 December 2026

The G06 terminal report is pinned by [Exoboot 28f4661](https://github.com/Garyu-tt/exoboot/commit/28f4661e0665e79425e5006b1829f65e19f70334).
The [Skrillex change](https://github.com/Garyu-tt/skrillex/commit/4e985fba8565c2a4dc59bc5fed15eabe93185793) covers both directions of FS and GS MOVUPS. The new Native15 build uses tree 839af90ffbcf328c72bf5f238849e2574e1dc863. It retains the installed1280 profile and the original G02 diagnostic inputs.

The [preparation manifest](preparation.sha256) covers the original 39 preparation files, before the addition of this note. Its SHA-256 is be06cced9f58f16f18f79e69afa4f1b93913f1fefd4270f1ead8ef1735086b22. Recreating the commands from the original CPIO produced a byte-identical [digest record](payloads.json) and the separate status command matched its independent generation.

In the integrated checkout, the [private inputs](G07-CONTROLS.md) and archived samples allowed 96 tests with zero skips. An additional 20 tests passed with the archived G01 frame, original Ubuntu font inputs and original presenter geometry. These include ten source coordinate tests, one interval interoperability test and nine analyzer tests. The G01 geometry matched the historical frame. The marker verifier rejected the synthetic two-colour collection.

~~~sh
sha256sum -c preparation.sha256
python3 -B -m unittest -v test_g07 test_g07_sender test_collect_g07_capture \
  test_g07_controls test_g07_isolation test_g07_package test_g07_reader \
  test_g07_proofs test_g07_client_interval
~~~

For the [coordinate checks](coordinates/README.md), also supply the private G01_SAMPLE and P1_ROOT. Use a fresh analyzer directory and the original libXfont2. During the isolated interval check, set TMPDIR to the working directory for its test-only fixture.

These results establish local verification of inputs, phase checks and image analysis. The runtime still requires a separate build audit, four physical CPU controls and independent ownership and memory checks. No process identity, guest readiness, client delivery or image from a new boot is inferred here.
