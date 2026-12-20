# G05 qualification on the existing Switch Lite boot

G04 [finished in the stock Mesa library](../p1-g04-native12-physical-20261220/G04-CLOSED-0345.md)
before client readiness. The new source includes the
[MOVLPS repair](https://github.com/Garyu-tt/skrillex/commit/9a88678ee1c9f0846b86dd0929d53230d5b8e97e)
and [legacy capset version handling](https://github.com/Garyu-tt/skrillex/commit/ab142452824a8bb188074b397857ba9d6cce2f28).
The G04 physical request fields are unknown. Its observed 0x1205
response cannot by itself identify a particular version or buffer size.

## Admission

The approved source is `ab142452824a8bb188074b397857ba9d6cce2f28`
with tree `c6c5089389064e635e48f0e9e6a0d48fb53c2f54`.
The original G02 initramfs, Ubuntu disk and kernel, 1536 MiB profile,
display transform, instruction budget and two-way cache remain fixed.
[Launcher checks](G05-LAUNCHER.md) require the real physical results of all
three full-profile tests, MOVD/MOVQ, TLS CALL and XMM half stores. The
serial G04_OWNER record independently reports 5753 twice for the old
launcher and supervisor. Inspection 0058 found the previous processes
gone and both new RAM paths unused. No older sample is a G05 input stream.

## Local validation

The following suite passed all 71 cases on December 20 with the private
G01 capture, G02 partial sample, G03 Xorg help prefix and six final G04
files available. The [sender and capture guide](G05-CONTROLS.md) lists
the common fixtures. Also set G01_SAMPLE, G02_SAMPLE, G03_HELP_PREFIX
and G05_PROOF to those four local sources. The suite does not communicate
with a device.

```sh
python3 -B -m unittest -v test_launcher test_g05 test_g05_sender \
  test_collect_g05_capture test_g05_controls test_g05_isolation
```

[Panel preparation](prepare_panel.py) changes the asymmetric Xmessage
string and the expected 978 set pixels in the original X font. The old
analyzer stays sealed. A second generation into the same folder fails.
All nine offline geometry tests passed, including the original G01
frame and the original libXfont2 PCF. For the two private fixtures
P1_ROOT locates the historical G01 and Ubuntu ELF directories and
P1_XFONT points to the exact library.

```sh
python3 -IB prepare_panel.py "$FRESH_ANALYZER"
(cd "$FRESH_ANALYZER" && python3 -B -m unittest -v test_panel_geometry)
```

A physical orientation result requires a matching guest window, producer
sequence, presenter capture and photograph of that same display content.
Host EGL strings alone cannot establish the guest renderer.
