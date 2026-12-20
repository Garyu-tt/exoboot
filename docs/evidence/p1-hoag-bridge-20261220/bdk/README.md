# Exoboot peripheral references for Switch Lite

Snapshot [Garyu-tt/exoboot](https://github.com/Garyu-tt/exoboot/tree/d55e77ea49607690278cf5ed10bc3d7a241ccfd0/bdk) at d55e77ea49607690278cf5ed10bc3d7a241ccfd0. BDK is an ordinary tracked directory (tree `a41f3cf429e8b87097715389476111e9f582d277`). No Git submodule entries or root .gitmodules appear in this revision. The directory has 155 C and 210 H files including bundled libraries. [api.tsv](api.tsv) selects 25 C files, 25 distinct headers and 59 public functions for this review. A declaration gives no guarantee that a given build links it or that a Lite has the named part.

**Practical choice.** Keep one ARM64 Linux owner for each physical resource. Use BDK as a source of board exceptions, coordinate examples, counters and testable ownership rules. Keep the guest on standard virtual interfaces. Consider a separate backend only after a measured gap justifies porting the relevant dependency chain and testing exclusive ownership. A running Linux driver and an independent BDK caller can race over the same bus, DMA or device state.

## Three different hardware selectors

Nyx identifies Icosa, Iowa, Hoag and Aula in `nyx/nyx_gui/frontend/gui_info.c:3200-3203`. Exoboot records Hoag / Mariko in `docs/exoboot-ui-r14-hardware.md:3`. The image targets in `KERNEL:15-18` are a crosswalk by product. Armada reports testing only OLED (`KERNEL:3`).

| Product | Board | Armada device tree stem | BDK panel family |
| --- | --- | --- | --- |
| Switch V1 | Icosa | tegra210-odin | 6.2 inch |
| Switch V2 | Iowa | tegra210b01-odin | 6.2 inch |
| Switch Lite | Hoag | tegra210b01-vali | 5.5 inch |
| Switch OLED | Aula | tegra210b01-fric | 7.0 inch OLED |

* **Panel identity.** The three size groups appear at `bdk/display/di.h:796`, `bdk/display/di.h:813` and `bdk/display/di.h:823`. The display code checks Aula and T210 separately (`bdk/display/di.c:357`, `bdk/display/di.c:364`). Lite candidates INL 2J055IA 27A, AUO A055TAN01 and SHP LQ055T1SW10 share cases at `bdk/display/di.c:541-543`. The exact panel on this unit remains unknown. VIC provides surface composition. 3D rendering is a separate capability.
* **Board identity.** Hoag selects SIO for the integrated gamepad (`bdk/input/joycon.c:1442-1443`). Distinct report handlers appear at `bdk/input/joycon.c:949` and `bdk/input/joycon.c:958`. Both HID and Nyx negate stick Y on the **non-SIO** path (`bdk/usb/usb_gadget_hid.c:182-195`, `bdk/usb/usb_gadget_hid.c:225-238`, `nyx/nyx_gui/frontend/gui.c:1209`, `nyx/nyx_gui/frontend/gui.c:1221`). Check each Linux axis once. This rule says nothing about touchscreen or panel rotation.
* **Chip generation.** HID and mass storage select USBD on T210 and XUSBD on the alternate path (`bdk/usb/usb_gadget_hid.c:402-405`, `bdk/usb/usb_gadget_ums.c:1856-1861`). Both are device roles. The SD/MMC driver checks T210B01 (`bdk/storage/sdmmc_driver.c:1354`). A generation match cannot select a panel or gamepad.

## Host services and open checks

| Area | Source fact | Linux-first use and next check |
| --- | --- | --- |
| Output | G08 reports Tegra graphics and 720×1280 fb0. Plane rectangles remained unavailable (`G08:36-45`). | Keep VirtIO GPU → VirGL → EGL. Check paired asymmetric content before applying a correction. fbcon rotation alone cannot identify the scanned-out plane. |
| Touch | A 5.5 inch vendor entry and a separate clone-dependent read path exist (`bdk/input/touch.c:37`, `bdk/input/touch.c:166`). | Probe capabilities of the existing evdev path. Check four corners and multitouch. The 90° presentation and inverse are separate (`tools/p1/native-presenter-geometry.c:21-24`, `tools/p1/native-presenter-geometry.c:42-45`). Check for a prior stmfts transform in the chosen stack (`KERNEL:47`). |
| Pad and buttons | BDK reads volume via GPIO. Its Hoag power GPIO comment accompanies a PMIC read (`bdk/utils/btn.c:25-34`). | Keep power policy on the host. Select raw **or** remapped evdev and verify guest VirtIO input events. Armada can grab the Lite gamepad and re-export via UHID. The reviewed replay accepts two read-only endpoints without feedback outputs (`KERNEL:44-46`). |
| Power and light | PMIC paths split by generation (`bdk/power/max7762x.c:151-157`). The VBUS exception is specific to Icosa (`bdk/power/regulator_5v.c:39`, `bdk/power/regulator_5v.c:89-90`). BH1730 has two calibration tables, but the reviewed selection uses the default (`bdk/input/als.c:47-48`, `bdk/input/als.c:56-57`, `bdk/input/als.c:111-112`). | Discover battery, charger and USB PD properties via Linux first. Verify units and unavailable readings. Treat light sensing as optional until identified on Lite. |
| Thermal and time | Fan handling checks T210 and Aula separately (`bdk/thermal/fan.c:50`, `bdk/thermal/fan.c:55`). TMP451 offsets vary by generation (`bdk/thermal/tmp451.c:72-80`). | Read Linux thermal, hwmon and clock data. Keep fan control with one owner. Compare telemetry under load. Avoid applying a second inversion or duplicating calibration (`KERNEL:49`). |
| Storage | BDK exposes status, counters and removal. The per-medium ownership model is a reference (`docs/exoboot-storage-owner-r68n40.md:3-11`). | Keep a Linux-backed image behind VirtIO block. G08 used a read-only root (`START:57`). Test any future overlay separately for persistence, exhaustion and cleanup. Avoid concurrent raw export. |
| USB and buses | API entries cover gadgets and a DMA observation helper. GPIO, I2C and UART are common dependencies. | Keep host and device roles separate. Check Linux input, block or audio class paths first. Gadget support alone gives no evidence of host enumeration, docking or video output. |
| Sound | The BDK filename and umbrella-header screen found no dedicated audio match. Armada describes playback via ADMAIF1 → I2S1 → ALC5639 with an rt5640 UCM profile (`KERNEL:48`). | Verify actual ALSA PCM, mixer routes, speaker and headphone switching on Lite first. A guest PCM transport, capture support and latency still need independent evidence. |

## Source and verification

The repository identifies hekate / Nyx (`README.md:9`). The root license is GPL v2 (`LICENSE:2`). The selected files use GPL-2.0-only notices except `bdk/power/max17050.c` and its header, which allow GPL-2.0-or-later. Preserve individual notices if adapting source. Contributors include naehrwert, CTCaer, langerhans, Samsung Electronics, Alan Stern and shchmue. Bundled libraries and Linux components require separate review.

`KERNEL` means docs/evidence/p1-armada-host-20261220/KERNEL.md. `G08` and `START` mean G08-CLIENT-1837.md and G08-START-1442.md in docs/evidence/p1-g08-native16-physical-20261220. In the TSV all paths are relative to bdk. Entries give the function name and definition and declaration line numbers. Header-only helpers use one number.

Run in this directory with a local Exoboot checkout containing the pinned revision and matching reviewed files.

```sh
python3 -B verify.py --repo ../../../..
python3 -B verify.py --repo ../../../.. --links
sha256sum -c SHA256SUMS
```

The second command prints pinned source links. Checks cover local Git tree metadata, exact referenced files, line ranges, named definitions and declarations, selected license notices and a narrow audio name screen. The screen checks BDK C/H paths and bdk.h includes for audio, sound, codec, I2S, AHUB, ALC56, RT56 and related names. It cannot rule out functionality under unrelated names. No network, repository program, hardware, runtime log or live measurement is needed.
