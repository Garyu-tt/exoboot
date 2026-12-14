# Isolated Profile15 Fixed128 qualification

This draft is stacked on the isolated Profile15 baseline (#246, `379bdfb`).
It does not import Nyx R24, telemetry, or change either legacy firmware pin.
The existing V4 path is still the default Profile15 asset. Fixed128 remains
an explicit, separate Profile15 selector with its own final path, temporary
path and digest; management version and report ABI stay unchanged.

The Fixed128 runtime is 2 MiB, pinned to Skrillex `cb07058` and SHA-256
`2d12fcc95237fa0367f076b502cf586d37bd3f64de3abd12465e0f2f9802a077`.
This stack preserves trial hold and checked-power requirements. Both ARM
builds and the old default, Profile7 and Profile14 qualification jobs
must pass together. A build or host test does not qualify deployment,
reset recovery, or execution on a physical Switch.

## Verify a downloaded build-only artifact

Keep the archive intact. Obtain the expected ZIP SHA-256, PR head, checkout
commit, run ID and attempt independently from the exact GitHub Actions run,
not from the ZIP. For a pull request, check that the checkout commit is the
recorded merge preview of the expected base and PR head.

```sh
python3 tools/exoboot/verify_profile15_candidate.py "$zip" \
  --archive-sha "$artifact_sha256" --variant native-fixed128 \
  --head "$pr_head_sha" --checkout "$checkout_sha" \
  --run "$workflow_run_id" --attempt "$attempt"
```

Select `native-v4` for the corresponding V4 artifact. The verifier never
extracts files or touches a device. Success only checks the integrity and
build-only identity of the artifact. It does not approve installation,
trial activation, hardware recovery, or guest boot.
