# G10 virtual output and the first guest prompt on Switch Lite

At 01:12:19 UTC on 21 December 2026 the [Native18 diagnostic](G10-START-0019.md)
returned the first guest shell prompt after P1GPU-DRIVER-PASS and P1GPU-END.
The [reader](verify_g10_prefix.py) checked both module insertions, the module
digests, attachment to virtio1, card0 and renderD128. In sysfs the guest
reported card0-Virtual-1 connected with 1280×720 first.

## Display path

| Boundary | Observation |
| --- | --- |
| Original guest driver | One scanout, cap sets 1 and 2, VirGL advertised. No EDID, resource blob, host-visible feature or context initialization. |
| Presenter view | hoag-virtual-v1, virtual 1280×720, flip_y=1, linear-full-nearest-crop |
| Presenter open | Native 720×1280, guest 1280×720, rotation 0, NVIDIA Tegra X1 (rev B), cpu_upload=0, readback=0 |
| Last complete presentation in this prefix | Producer and consumer 64, 62 resource frames, two clears, no cursor or readback |

The native mode stays portrait. The virtual correction changes the mapping
relative to G09. [Handheld metrics](handheld/metrics/README.md) require
independent reference and panel landmarks. These records alone establish
neither physical text orientation nor equal scale along the two axes.
No visible application, 3D rendering or Plasma claim follows from fb0.

## Boot events

Times are seconds on the guest clock. The later dmesg copy is excluded.

| Guest seconds | Event |
| ---: | --- |
| 71.850814 and 71.901603 | MMIO block and GPU regions, IRQs 5 and 9 |
| 97.938538 | Released 8,808 KiB of initrd memory |
| 151.870563 | Watchdog soft lockup of 26 seconds, note_page_pte+0x9 |
| 171.453011 | First W+X check passed |
| 195.870823 | Watchdog soft lockup of 22 seconds, ptdump_pte_entry+0x56 |
| 205.451738 and 205.465782 | Second W+X check passed, kernel ran /init |
| 215.245437 through 215.284932 | The guest reported the feature set and cap sets |
| 215.345008 | virtio_gpu initialized on minor 0 |
| 217.354513 and 219.023207 | 160×45 text console and virtio_gpudrmfb fb0 |

## Private observation seals

The reader checked 273 complete pairs. The last reported 2,185,051,763
retired instructions, 271,735 calls and 3,146,681,641,040 elapsed ns.
The snapshot is non-atomic. Its time bounds the observation of a prompt.

| Record | SHA-256 |
| --- | --- |
| 01:12:19.102276 UTC snapshot | `481f5a67ec45ad113b77c89bc6bbd4a1719ab6318e8062842af1fdfea1260963` |
| Requests | `ae558cf204e0a701fbb063a51f304937fe806b44fd16201562a8583420d383e4` |
| Guest serial, 54,520 bytes | `9e9b2d2c657db0c6337dea402243661b207886739968f86f2513c8dff5d338c0` |
| Runner, 1,260,675 bytes | `dbe67c8ccc11df2f184a942959830f13f7cc3c210e358735889d33e19418da05` |
| First prompt anchor configuration | `a165add31717085f557c440b07b394d59c738f311c23d7fe0f55181b3c03102d` |

The live check matched the boot, process and parent identities, argument
vector, sole FIFO endpoints, empty delivery inventory and exact serial
length and digest. Presentation had advanced to 101 by then. One readiness
payload was delivered with status 0 and stable identity. Delivery and the
terminal echo do not establish guest execution.
