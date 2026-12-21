# G08 modesetting and the first two Xorg checks

After [supervisor dispatch](G08-DISPATCH-1654.md), the first two complete
status responses on 20 December 2026 both indicated **pending**.
Each response had the expected begin, end and prompt. Neither contained
an exit code or a READY record. No client input or capture was issued.

| Observation UTC | First check | Second check |
| --- | ---: | ---: |
| Delivery time | 17:05:52 | 17:18:35 |
| Input number | 0130 | 0132 |
| Prior guest log bytes | 68,457 | 71,847 |
| Completed observation | 17:08:30 | 17:20:56 |
| Resulting bytes | 71,847 | 75,322 |
| Response body lines | 47 | 48 |
| Complete counter pairs | 625 | 672 |
| Retired | 5,002,438,906 | 5,378,611,282 |
| Calls | 619,646 | 667,282 |

Each delivery followed an independent live check of the process, parent,
start tick, boot, argument bytes, input handles, receipt set, prompt and
whole serial prefix. The queue audit matched all 132 transport receipts
through the second delivery.

The X server identified itself as 1.21.1.11. The log reported an
already loaded modesetting driver and missing fbdev and vesa modules.
It then selected /dev/dri/card0 through modesetting, with depth 24,
32 bits per pixel and TrueColor, and loaded libglamoregl.so. The
last timestamped line in both tails was at guest time 545.606.
The second response added a warning about disabling the shader disk
cache on the read-only filesystem. The original root stayed read-only.
No authenticated client, accelerated rendering or panel result is inferred.

## Whole guest measurements

Intervals use complete paired runtime and fixed-cache records in successive
prefixes. They include the guest diagnostic shell and kernel activity.

| Interval | Runner ns | Retired | Lookups | Misses | PC mismatches | Successful emissions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Dispatch to first check | 822,532,437,134 | 392,214,672 | 193,255,785 | 92,685,143 | 92,575,914 | 92,682,197 |
| First to second check | 745,463,263,882 | 376,172,376 | 185,714,421 | 78,492,588 | 78,348,881 | 78,490,624 |

| Private evidence | SHA-256 |
| --- | --- |
| First snapshot | `11e681e1cd84d0c696a7e621c81059fd88fbc93e7fbf2faed96ac01a713d4a11` |
| First serial prefix | `c4b8367f71a964673d1b39e9d9f5e90ee2f6efed21f847590c08f0c33682881e` |
| Second snapshot | `669f6312179849a67c7612d561e96b248b3eeec1a8a91a7c40efd54fdf1f541d` |
| Second serial prefix | `09d4e26a72d61df1aa8e1dc97c284030e14e85c672fe6fb5b6d898807381436a` |
| Local ordered index through 50 snapshots | `e51b967194fafa5188a64f0e643231ebed4c99a3389e9062c48fc8f1f2813082` |
