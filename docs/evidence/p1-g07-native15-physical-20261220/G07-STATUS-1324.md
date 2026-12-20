# Physical G07 first Xorg status on 20 December 2026 UTC

The original modesetting driver selected **/dev/dri/card0**, depth 24
and 32 bits per pixel. Xorg loaded libglamoregl.so. No display number,
numeric exit code or authenticated ready response was in this poll.
The missing fbdev and vesa modules were reported before modeset(0)
selected the DRM device. Whether EGL initialization succeeds remains open.

The same runner returned a prompt after [dispatch](G07-DISPATCH-1311.md).
The 13:21:38 observation still had the same 68,709-byte guest prefix.
Inspection 0103 confirmed the process, its parent, argv and exclusive
input. Delivery 0104 at 13:22:05 UTC carried exactly one status query.
At 13:24:31 a new 72,099-byte guest prefix contained one complete
response and a fresh prompt. The offline phase check returned pending.
A later read at 13:29:11 still had that guest digest. No client input
or capture request was needed to identify this phase.

The [timeline](G07-PROOFS.md) through 13:24:31 covered 47 separately
stored non-atomic observations and 622 complete statistics groups. The
last pair recorded 4,978,433,684 retired instructions, 616,757 calls and
8,532,583,707,787 elapsed ns. From the last complete pair in the
dispatch observation to this one, the differences were:

| Counter | Difference |
| --- | ---: |
| Retired instructions | 368,170,068 |
| Runtime calls | 45,528 |
| Cache lookups | 181,682,256 |
| Misses | 86,466,287 |
| PC mismatches | 86,362,821 |
| Emitter calls | 86,558,423 |

The difference is about 488,555 instructions per second of runner
time including waits. It covers the whole guest. The 285 memory samples
had a peak VmHWM of 212,388 KiB, minimum MemFree minus CmaFree of
1,816,840 KiB and a maximum gap of 30.01 seconds. The presenter logged
1,598 swaps with producer equal to consumer, 1,596 resource swaps,
two clears and no readbacks. These figures do not establish guest 3D,
the contents of a frame, or visibility on the panel.

| Private input | SHA-256 |
| --- | --- |
| 13:24:31 snapshot | `d0a31c069fca7aab6d3b4e64ee6787df04fe0a14377c0cdee578c7d3c0648100` |
| Guest log | `67701f490170a9411e08768a25ab94c9b402631f77c5ee8b02a1dc9978227e27` |
| Runner log | `efb67c5f951b6a91c02fb0b9394a4fd5fff3c258b0fe15044e990911d2f35b2e` |
| Ordered snapshot chain | `106b10fb4b5a76bcf23fd4ce4d0b959e33fa0cfcbdbae73aa696306b799427ee` |
| 13:29:11 snapshot | `63e91d8f72768b245e4c5f28093a4dbc5a724958065774e83c950d3e9b7424cf` |

## Separate local collection check

[check_collection.py](check_collection.py) calls the existing interval
checker and validates the receipt against the binding, validation output,
five static files, publication records and both original log prefixes.
It checks the GPU profile, progress and cache accounting through the
unique completed capture row. It allows a terminal record after that
row. The original bound reader and sender keep their existing seals.

In synthetic records the previous interval result stayed identical
when a duplicate runtime record, early final record, accounting fault
or conflicting renderer profile appeared between RESOURCE and capture.
The additional check rejects all four. It also checks missing cache
records, miss partition, mismatched call counts and lookup totals.
Run the following beside the [proof index](G07-PROOFS.md) with the
private offline inputs from the [control notes](G07-CONTROLS.md).
Both ordinary and optimized Python passed 56 tests. No physical
collection had occurred at this observation.

```sh
for flag in -B -OB
do
  python3 "$flag" -m unittest -q test_collection test_g07_client_interval \
    test_g07_reader test_collect_g07_capture test_g07_proofs || exit 1
done
```

For a complete local collection use the same four ordered observations,
configuration seal, publication and collection arguments as the final
invocation of verify_g07_client_interval.py in the proof index. Preserve
that original JSON for the coordinate check and store this additional
result separately.
