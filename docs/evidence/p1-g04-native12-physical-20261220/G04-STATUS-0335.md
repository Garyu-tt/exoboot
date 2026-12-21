# Native12 on Switch Lite reached the stock Ubuntu Xorg modesetting driver

After [supervisor dispatch](G04-DISPATCH-0322.md), one status query
observed X.Org X Server 1.21.1.11, its modesetting driver using card0
and the stock glamoregl module. The complete G02_STATUS_BEGIN and
G02_STATUS_END pair **did not include G02_STATUS_READY**. The guest
returned to the existing shell. There was no client request or signal.

## Boundaries on 2026-12-20 UTC

* 03:31:39.727627, 4962468467 instructions. The serial prefix still
  matched the 68375-byte dispatch record. The presenter logged 124
  further resource updates with no new import.
* 03:31:59, host command 0056. Same boot, PID 6359, start tick 18172235,
  parent 5753, original argv, two expected FIFO owners, prefix hash,
  real prompt, producer and consumer 1631.
* 03:32:07, command 0057. Status delivery reserved for that prefix only.
  Host delivery status 0 and stable identity. The next prefix grew by
  only 12 bytes, which could not establish even a full echo.
* 03:35:25.709450, 633 samples, 5066515663 instructions, 627385 calls,
  no accounting fault. The 420-byte input echo matched the sealed
  payload after undoing the BusyBox terminal's CR CR LF wraps.
  A separate, complete status response and new prompt were present.

## Selected Xorg and guest records

```text
X.Org X Server 1.21.1.11
[   559.679] (II) modesetting: Driver for Modesetting Kernel Drivers: kms
[   560.854] (II) modeset(0): using drv /dev/dri/card0
[   560.878] (==) modeset(0): Depth 24, (==) framebuffer bpp 32
[   560.912] (II) Loading /usr/lib/xorg/modules/libglamoregl.so
[   563.740] (II) Module glamoregl: vendor="X.Org Foundation"
```

This was Ubuntu x86_64 6.8.0-151-generic with xorg-server
2:21.1.12-1ubuntu1.9. The optional fbdev and vesa loads failed, but the
server proceeded with modesetting. At this point the last presenter
record was still producer = consumer = 1631, resource 2. Loading the
module does not demonstrate glamor acceleration, successful EGL setup,
a working display connection or any client pixels.

| Private record | Bytes | SHA-256 |
|---|---:|---|
| snapshot.json | | b2f8963ff34b9efc444edb19ee5f67adfa43e026f51490784b3ddeafa0bce39e |
| serial.log | 71765 | 69b8146ac13a3105a8cb6a97bf4ffe86ad3eb401764a87c9761169e5173e3b2f |
| runner.log | 4028617 | ed3f6ea6f03a8825179c854e8782ab03a37bbde0b82da2ae096a8ba379e14cd6 |

The [corresponding Native11 observation](../p1-g03-native11-physical-20261219/G03-XORG-0026.md)
was at 5803183855 instructions. Different boot timing, the G03 transport
recovery and different sampling boundaries preclude an isolated speed
comparison. This record alone cannot prove that the earlier libLLVM
instruction was executed.

Set the same private inputs as the dispatch checks and add the snapshot
below. The three suites passed all 20 tests with and without Python
optimization. No raw authentication material is required in Git.

```sh
export G04_FIRST_STATUS="$OBS/proof-20261220T033525.709450Z"
python3 -B verify_g04_xorg.py "$G04_FIRST_STATUS" pending
python3 -B -m unittest test_g04_xorg test_g04_readiness test_g04_sender
python3 -B -O -m unittest test_g04_xorg test_g04_readiness test_g04_sender
```
