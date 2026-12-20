# Linux-NX on Switch Lite — host integration review

**Armada packages a Lite target. The port author reports testing only OLED.** Lite panel, touch, motion axes, audio, Bluetooth, fan and built-in controls remain unverified. Docked TV output is outside this setup (`README.md:11–14`, `KNOWN-ISSUES.md:18–42`).

References start at Armada `8c71a6a5cefb5712406d1298152187daef892104`, `devices/nintendo-switch/`. Pnnnn denotes the numbered file in `kernel/patches/`, with line numbers in that patch. U means `system_files/usr/`, J means `src/joycon-procon/joycon-procon.c`. E and S denote the local public Exoboot and Skrillex source trees. Static source review only.

## What the build selects

All 21 patches match the order in `kernel/PATCHES.md:8–57` (99 hunks, 41 distinct target paths). Seven are marked Armada. The other fourteen headers match the listed commit IDs. P0016 records a local merge resolution. This checks inventory and provenance labels only.

`kernel/build-kernel.sh:9–11,20–43` selects switchroot Linux-NX `nx/v7.4`, default abbreviated revision `07e0c419b`, overridable via `LINUX_NX_COMMIT`. It applies the series, merges `armada.config` into `nintendo_switch_defconfig`, runs olddefconfig and builds Image, DTBs and modules. For reproduction retain the resolved full commit, release, final config and matching artifacts. The fragment requests Nintendo HID/FF, USB gadget serial and IIO triggers/ICM42607 SPI (`kernel/armada.config:17–33`). Verify UHID, actual sensor drivers, Nouveau and Tegra DRM in the resolved build. P0002:10–18,407–448 covers EL0 instruction emulation, reviewed separately.

| SKU | DTB stem | Boot ID / revision | Gamescope size hint |
|---|---|---|---|
| 0 V1 | tegra210-odin | ODIN / 0 | 137×77 mm |
| 1 V2 | tegra210b01-odin | ODIN / b01 | 137×77 mm |
| 2 Lite | tegra210b01-vali | VALI / 0 | 122×68 mm |
| 3 OLED | tegra210b01-fric | FRIG / 0 | 155×87 mm |

`build.sh:142–146`, `boot.txt:111–116,166–184`, `U/lib/armada/devices/nintendo-switch-*.conf:1–12`. The loader checks index, ID and revision. No patch directly modifies Vali's board DTS.

**Fric only.** P0001:12–25 wires the USB2 device controller. P0004:19–37 reassigns UART-B from debug to the right rail with inverted TXD/RTS. P0020:19–35 supplies BCM4356A3's 32 kHz PMC blink clock, changes GPIO polarity and drops host-wake IRQ. P0018:45–53 and P0019:54–76 separately recognize the default BCM address and retain address validation without patch firmware, skipping sleep IRQ setup then.

P0017:19–27 adds `nvidia,sd-ddr200` on Fric's `mmc@700b0000`. The patch describes SDR104 fallback on card refusal or failed tuning. Mainline boot suppresses a separate L4T property, `enable-ddr200` on `/sdhci@700b0000` (`U/libexec/armada-switch/boot-update:106`, `boot.txt:375–399`). Neither switch establishes Lite card timing or throughput.

## GPU, display and suspend

| Patch lines | Effect and boundary |
|---|---|
| P0005:93–116,137–178 · P0006:7–25,55 | Clean up registered PMC wake callbacks on failed probe. The separate P0006 adds Tegra210 wake event 24, GPIO PX.5. |
| P0007:74–79 · P0008:191–249,321–361 · P0009:72–79 | Suspend/resume DFLL, restore SMMU tables and clients via MC noirq callbacks, correct a running PLL at the wrong rate. |
| P0010:35–59 · P0011:29–36 · P0012:46–71 | GPU clamp helper, disabled-devfreq stub signature, release only acquired Nouveau client references. |
| P0013:69–76,92–107 · P0014:118–143,167–194 · P0015:96–130 | Initialize graphics units before query, scale kernel GM20B ticks by 625/384 while preserving raw user time, propagate PMU WPR failure or 1 s timeout. |
| P0016:277–299,436–539,681–700 | Stop devfreq first and restart last. Rail gating requires VDD, MC reset, no PM domain and successful clamp. Isolation must succeed before rail cut. |

Wake rules enable power and volume keys (`U/lib/udev/rules.d/62-armada-switch-wakeup.rules:1–4`). Whole-system resume remains unresolved. The default blanks the display and freezes the session with continued battery drain (`U/lib/armada/devices/nintendo-switch-common.conf:9–12`).

Armada stages uncompressed GM20B, XUSB and BCM firmware early (`build.sh:46–85,117–127,236–249`). Nouveau/NVK renders while Tegra DRM handles KMS. Gamescope selects a separate KMS device for dma-buf import when needed. Mesa checks Wayland presentation across platform/host1x devices and admits GM20B without claiming Vulkan conformance (`packages/gamescope/patches/9001*:13–37`, `packages/mesa/patches/1070*:48–73,1071*:38–64,1075*:41–59`). Only the Nouveau Vulkan ICD remains (`build.sh:200–206`). OLED startup traps are reported.

**Exoboot integration requires separate qualification.** L4T uses nvgpu and NVIDIA 32.3.1 EGLDevice/EGLStream. The current presenter requires an actual stream. Skrillex can borrow its display for upstream virglrenderer and VirtIO GPU (`E/tools/p1/host-egl-probe.md:19–21,34–45`, `E/tools/p1/native-output-device.c:25–36`, `E/docs/p1-native-presenter-probe.md:3–21`, `S/tools/linux/replay_gpu.c:42–76`). A Linux-NX host needs validated GL context creation, scanout import, format/modifier compatibility, synchronization, panel orientation and teardown. Host NVK availability alone establishes neither guest rendering nor displayed guest frames.

## Controls and peripherals

* **Input ownership.** The image masks InputPlumber and enables joycon-procon despite the P0021 index note (`build.sh:169–197`). Udev hides raw rail/Lite devices (`U/lib/udev/rules.d/69-armada-switch-joycon.rules:1–6`). The service takes exclusive EVIOCGRAB ownership of matching evdev devices, including `Nintendo Switch Lite Gamepad`, and presents wired Pro HID 057e:2009 via UHID (J:94–97,428–448,480–546,1035–1055). Exoboot's HOAG SIO selection belongs to its bootloader (`E/bdk/input/joycon.c:1442–1450`).
* **Motion and feedback.** P0021:91–171,181–201 adds triggered XYZ buffers, timestamps and runtime PM. J:207–298,656–686,731–831 prefers the console IMU over SIO, uses IIO hrtimer triggers and calibration or nominal values. Each 100 Hz report repeats one rotated sample three times (J:46,867–891). J:376–400,568–650,965–977 attempts rumble using the stronger channel for Lite, updates rail player LEDs and right home LED, and defaults missing battery data to full. Physical Lite feedback remains unproven.
* **Guest boundary.** Skrillex maps up to two read-only evdev endpoints with no FF/LED output callback (`S/tools/linux/replay_input.h:9–13`, `replay_input.c:50–68`, `evdev_input.c:41–61,125–130`). Select one input owner and rediscover capabilities. S36's event3/event6 are host-specific (`E/docs/evidence/p1-stock-installed1280-candidate-20261220/candidate.py:65–71`).
* **Touch.** The left-mounted 720×1280 panel uses a Gamescope/libinput stmfts transform (y, 1−x) for 270°. Exoboot's 90° presentation maps (1−y, x). Check all corners through the selected input path before combining rotations (`U/lib/udev/rules.d/61-armada-switch-touchscreen.rules:1–7`, `E/tools/p1/native-presenter-geometry.c:21–24,42–45`).
* **Audio and light.** Playback-only UCM connects ADMAIF1 through I2S1 to ALC5639 with mutually exclusive speakers/headphones (`U/share/alsa/ucm2/Tegra/rt5640/Nintendo-Switch-HiFi.conf:1–14,41–89`). Optional OLED BH1730 IIO brightness control defaults off, selects a sysfs backlight and skips blanking (`U/libexec/armada-switch/auto-brightness:1–9,54–71,89–134`).
* **Power.** P0003:24–78 inverts hwmon PWM on both Tegra NX includes, mapping 0–255 off-to-full to raw duty 255–1. Balanced selects schedutil, no CPU underclock, GPU 0–1 and moderate cooling. Relaxed/moderate/aggressive curves start at 51 and reach 255 at 88/82/76 °C. Optional policy0 caps are 1785/1428/1020 MHz (`armada-patches/0004-power.patch:12–58`). Exoboot's bootloader inverts its own 0–236 scale and reads RPM separately (`E/bdk/thermal/fan.c:35–44,66–94,116–157`). These profiles provide no measured Lite thermal limits.
