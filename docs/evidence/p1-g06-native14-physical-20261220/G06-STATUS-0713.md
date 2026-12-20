# G06 first physical Xorg status on 20 December 2026 UTC

The original X server reached modesetting, card0 and the glamoregl module
in the physical installed1280 diagnostic. The first status block did not
contain a numeric display or exit record. No G02_STATUS_READY was present.
A completed status response alone cannot establish that the server is
still live, that EGL has initialized or that it can handle clients.

## Input and response

* After the [dispatch](G06-DISPATCH-0700.md) the 07:10:15 observation
  still contained the same 68,567 serial bytes, the returning prompt,
  613 runtime rows, 4,906,314,167 instructions and 608,979 calls.
  Presenter frame 1,818 had producer and consumer 1,818.
* Inspection 0082 confirmed that exact serial digest on the same host boot,
  PID 20418, parent 19716 and start tick 19505301. The arguments matched,
  both prior process handles pointed at the empty FIFO and only the three
  existing delivery directories were present.
* 0083 delivered one status input at 07:10:43 UTC for that specific prefix.
  The writer reported zero and stable process identity. No input was
  repeated. The next complete guest response included the matching echo
  of the 420-byte input, 47 body rows between the status markers and
  the new guest prompt at the 07:13:46 snapshot.

## Selected observations

The reported server was X.Org X Server 1.21.1.11 with Ubuntu xorg-server
package 2:21.1.12-1ubuntu1.9. One further modesetting load reported
already loaded. The optional fbdev and vesa loads reported missing
modules. Subsequent guest lines established the following sequence.

| Guest log time, seconds | Observation |
| ---: | --- |
| 592.323 | Modesetting driver for KMS |
| 593.464 | modeset(0) using /dev/dri/card0 |
| 593.491 | Depth 24 and framebuffer bpp 32 |
| 593.498 | TrueColor visual |
| 593.524 | Loading /usr/lib/xorg/modules/libglamoregl.so |
| 596.260 | Module glamoregl from X.Org Foundation |

There was still only one presenter import, resource 2, texture 1, 1280x720,
format 2, flags 1. The latest frame remained 1,818, including 1,816 resource
frames and two clears with no readback. No client or capture input was used.

## Reproduction with private observations

Use the [G06 Xorg prefix verifier](G06-PROOFS.md) with all four anchors,
the pre-input observation in dispatch mode and the response in pending mode.
The reviewed snapshot hashes and final prefix lengths are below. All 13
sequential observations matched their respective earlier serial, runner
and memory prefixes. The last of 626 paired runtime and fixed-cache samples
reported 5,010,358,540 instructions, 622,131 calls and no accounting fault.
The 287 memory samples included a maximum observed VmHWM of 227,336 KiB.

| Record | SHA-256 |
| --- | --- |
| Before input | `508ca6c2950e177f4f35920fd30fd51d7e8161d058057c6d73178dedfd7bdfac` |
| First response | `661b668b5c78a7e1912619542cf9353a483ba727e808122d357360a1eb4ddf77` |
| Serial, 71,957 bytes | `7437dfce9492534113dbc1ad669437a77dfc5e1a4659f082600d5c61a16dc472` |
| Runner, 3,940,821 bytes | `488d93f6f036bcfacf7159223be2a022a1f4446473525dc448aadea89c4d1842` |
| Ordered 13-snapshot digest | `3c477118e26a969de5d998c90a5631170a1acfded68f2283273f103252fcd19b` |

This is a historical prefix. It makes no claim about later observations,
the renderer used by a guest application, the physical LCD or Plasma.
