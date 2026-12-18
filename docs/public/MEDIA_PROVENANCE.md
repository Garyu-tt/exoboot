# Media provenance / Происхождение изображений

[Documentation](../README.md) · [Gallery](GALLERY.md) · [Credits](CREDITS.md)

## Evidence, kept intact

The screenshots in this presentation are byte-for-byte copies of previously
published repository evidence. The presentation work did not rerun or relabel
those hardware or application tests. Exact SHA-256 values, source commits and
paths are in [provenance.json](../assets/screenshots/provenance.json).

| Asset | What it is | Capture conditions | Source |
|---|---|---|---|
| [companion-home.png](../assets/screenshots/companion-home.png) | Native Windows screenshot | B130, offline mode; no device telemetry | [Pinned source](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/b130-takeover-20261217/windows-gui/home-restored.png) |
| [companion-zephyr.png](../assets/screenshots/companion-zephyr.png) | Native Windows screenshot | B130, four-section Zephyr drawer; offline mode | [Pinned source](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/b130-takeover-20261217/windows-gui/shade-on-home-confirmed.png) |
| [companion-settings-light.png](../assets/screenshots/companion-settings-light.png) | Native Windows screenshot | R02, light-theme settings; offline mode, 120 DPI | [Pinned source](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/tools/exoboot/companion/review/windows-r02/r02-public-settings-light.png) |
| [exoboot-web-telemetry.png](../assets/screenshots/exoboot-web-telemetry.png) | Real Chromium screenshot | R03 Web UI; all displayed telemetry is synthetic | [Pinned source](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/design/exoboot-ui-r03/review/web/browser/web-telemetry-shared-theme-1280.png) |
| [switch-linux-s27.png](../assets/screenshots/switch-linux-s27.png) | Physical framebuffer capture | S27 guest UART mirrored to the ARM64 host console; not guest GPU output | [Pinned source](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/p0-physical-linux-20261217/first-physical/fb27-shell-landscape.png) |

### Physical S27 framebuffer

The [independent pixel-chain review](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/p0-physical-linux-20261217/first-physical/fb27-independent-pixels-review.json)
verifies the exported physical `fb0` bytes and their conversion to the published
1280 × 720 landscape PNG. Guest serial output was mirrored onto the ARM64 host's
console. The image records the diagnostic guest shell and command response;
it is neither a camera photograph nor evidence of a guest display driver,
KDE, or guest GPU acceleration. The existing landscape conversion is an exact
90-degree rotation; the source image is not cropped or retouched here.

## Newly drawn assets

The new logos, banners, architecture drawings and social previews are editable
SVGs with their generator and typography license in
[design/public-identity](../../design/public-identity/). Architecture images are
schematics, not measured performance plots or captured machine traces. Their
solid/dashed styles identify existing code/recorded experiments and integration
direction. Source-linked qualifications remain in [Status](STATUS.md).

The Exoboot mark keeps the two original chevron paths from
[the R01 vector source](https://github.com/Garyu-tt/exoboot/blob/cf9ff9b9ada756b3314d289116637a037e3af9f6/design/exoboot-vector-r01/svg/brand/exoboot.svg).
The Skrillex mark is a new drawing for this presentation. Design and rendering
were prepared with ChatGPT agents under Mirbi's direction; this does not change
the authorship of the software, original assets or captured applications.

## Русский

Скриншоты перенесены из опубликованных доказательств **без изменения байтов**.
Эта работа по оформлению не является повторным запуском аппаратных или
прикладных испытаний. Хеши SHA-256, коммиты и исходные пути приведены в
[машиночитаемом реестре](../assets/screenshots/provenance.json).

Кадр S27 получен из `fb0` физической Switch Lite: последовательный вывод
диагностической x86-64 Linux передавался в консоль ARM64-хоста. Он подтверждает
наблюдавшуюся оболочку и ответ на команду, но не гостевой графический драйвер,
KDE или GPU-ускорение. Это захват памяти framebuffer, а не фотография дисплея.
Опубликованный горизонтальный кадр — точный поворот исходных пикселей на 90°;
при подготовке оформления он не обрезался и не ретушировался.

Новые логотипы, баннеры, схемы и Social Preview имеют SVG-исходники и генератор.
Схемы объясняют архитектуру, а не выдают иллюстрацию за замер производительности
или машинную трассу. Два шеврона Exoboot сохранены из R01, знак Skrillex нарисован
для этого оформления. Материалы подготовлены агентами ChatGPT под руководством
Mirbi; авторство исходного кода, прежних ресурсов и изображённых приложений
остаётся за их авторами.

## Application capture records / Источники снимков приложений

- **B130 Home and Zephyr:** the [capture audit](https://github.com/Garyu-tt/exoboot/blob/711f21f972383b73df945f0c9f72648e64b15332/docs/evidence/b130-takeover-20261217/windows-gui/audit-notes.json)
  designates `home-restored` and `shade-on-home-confirmed` as authoritative frames.
  Both show the native Windows application in offline mode.
- **R02 light settings:** [Windows QA](https://github.com/Garyu-tt/exoboot/blob/b0737db613d491d8c71fb6db922cc891b322c5c5/tools/exoboot/companion/review/windows-r02/COMPANION_WINDOWS_QA.md)
  binds the 1457 × 982 public crop to the tested native executable and 120 DPI.
  It is an earlier R02 capture, not a B130 light-theme test.
- **R03 Web:** [renderer validation](https://github.com/Garyu-tt/exoboot/blob/b0737db613d491d8c71fb6db922cc891b322c5c5/design/exoboot-ui-r03/review/web/WEB_VALIDATION.md)
  records real Chromium with a synthetic gateway. Every sensor value in the
  chart comes from the test fixture, not a measured Switch session.

B130 Home и Zephyr — реальные снимки нативного приложения в офлайн-режиме.
Светлые настройки относятся к более раннему R02 и не доказывают проверку светлой
темы в B130. Веб-интерфейс снят в настоящем Chromium, но все показания графика
предоставлены тестовым шлюзом.

## Device compositions / Презентационные рендеры устройства

[exoboot-device.svg](../assets/brand/exoboot-device.svg) places the existing
[R02 console reference](https://github.com/Garyu-tt/exoboot/blob/b0737db613d491d8c71fb6db922cc891b322c5c5/design/exoboot-ui-r02/screens/exoboot-home.svg)
inside a newly drawn handheld illustration. It visibly says **R02 REFERENCE UI ·
SYNTHETIC READINGS**. This is a design reference, not a photograph or console
screenshot. The reference screen's SVG is retained unchanged at
[design/public-media/upstream](../../design/public-media/upstream/exoboot-home-r02.svg).

[switch-s27-device.svg](../assets/brand/switch-s27-device.svg) uses the real S27
framebuffer inside the same illustration. Only its placement and display scale
change; the original PNG remains available separately. The frame itself is
illustrated. Neither composition establishes an additional hardware test.
[render.py](../../design/public-media/render.py) rebuilds both SVGs and PNGs.

В первом рендере корпуса используется существующий векторный эталон R02 с
синтетическими значениями, явно обозначенный как проектное изображение. Во втором
вставлен настоящий кадр S27, а корпус остаётся иллюстрацией. Эти композиции не
являются фотографиями и не добавляют новых результатов аппаратных испытаний.
