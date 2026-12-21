# Offline S36 wide-y GLX application review

This optional adapter connects two published checks on a **single closed archive**. No live application, guest, disk image, transport or hardware is needed. The test archives are synthetic. They use the public candidate identifiers as example metadata and never replace a package pin or bypass the candidate check.

## Why an adapter is needed

The stock GLX checker in `p1-glx-control-queue-20261220/review_application.py` remains usable for guest-only evidence. Its optional enclosing host check calls the original `check_submits.inspect`, which requires the historical 90-degree argv and presenter. This rejects the current S36 output selector `720x1280:0:wide-y`. The test reproduces both outcomes on the same synthetic archive.

1. `check_wide_glx.py` first calls the published `p1-stock-plasma-wide-20261221/check_wide_interval.py` public verifier. This includes the actual observed candidate report pin, the four-row parser, exact argv, adjacent virtual view and opening records, boot and Plasma prefix, original reports, shared owner and two conservative samples before reply.
2. It loads a private copy of the original application checker with the pinned wide-y host parser as its `check_submits` dependency. The application code is unchanged. The full optional host path runs on the same interval, binary and Plasma receipt, including `check_runner_boot` and `nonempty_bound`. Parser imports are restored immediately. Use it as a standalone offline checker.
3. The nested `glx` output is the original application review. The outer `interval_review_sha256` binds the exact recomputed wide-y interval JSON including its final LF. No supplied host summary is accepted as evidence.

## What the lower bound means

Let A be successful fenced submissions from the recorded application threads in a single stable context. Let C and N be all completed and nonempty device submissions across the **entire enclosing host span**. All recorded control-queue requests must have matching successful responses. The observed successful submission count may not exceed C. The conservative minimum for this application is A − (C − N), and it must be positive. The guest event rows contain no payload length.

The independently bounded application acquisition strictly contains the Plasma receipt. The entire acquisition must in turn fit between the latest possible first sample and the earliest possible last sample of the outer pair. Guest and host clock values remain separate.

In the synthetic comparison, groups 4 and 5 always show two completed, nonempty device requests. For A = 2 and zero, one or two empty requests anywhere in the outer interval, the application bound is respectively two, one or zero. The final case fails. The inner delta is never assigned to the application. No individual draw, native Wayland client, Xwayland peer, panel orientation, visible result, physical session or hardware acceleration is established.

## Reproduce

Use the local Exoboot checkout for pinned public sources. From this working directory run

```sh
export EXOBOOT_ROOT="$(cd ../../.. && pwd)"
python3 -B -m unittest -v test_wide_glx
python3 -OB -m unittest -q test_wide_glx
```

The seven tests use temporary synthetic archives under this directory. They include the historical host incompatibility, strict time equalities, missing pre-reply coverage, renderer and owner mismatches, queue context and response conflicts, loss, modified archives, repeated CLI pins and the outer empty-request bound.

For an existing closed archive use the union of the published wide-y and GLX input files. Keep the same original `receipt.json` and `serial.log`. Supply five independently retained SHA-256 values.

```sh
python3 -IB check_wide_glx.py "$ARCHIVE" --evidence "$EXOBOOT_ROOT/docs/evidence" \
    --application-sha256 "$APPLICATION" --link-sha256 "$LINK" \
    --receipt-sha256 "$RECEIPT" --interval-sha256 "$INTERVAL" --binary-sha256 "$BINARY"
```

The application digest covers `application.json`. The remaining pins match the published wide-y interval interface. In Python the entry point is `verify(folder, application_sha256, link_sha256, receipt_sha256, interval_sha256, binary_sha256, evidence=...)`. Only a successful review emits a result. This comparison assumes complete, authentic observations of the same original execution.
