# Read-only Lite memory sample with Xorg and an authenticated X client

The [display checks](../p1-g08-native16-physical-20261220/G08-CLIENT-1837.md)
ran on the same Native16 process. At 18:41:32 UTC on 20 December 2026 its
RSS was 365,168 KiB. The host had 1,640,304 KiB free outside CMA and
9,216 KiB of the CMA pool in use. These figures are distinct from the
later table. Neither observation is an admission decision for a new run.

At 18:45:29 device UTC, read-only host request 0145 failed in the shell
utility parser, producing no counts. Its 86-byte response had SHA-256
`f77c87d3046d0a4ff66fb6f6dd495656d6936cfb0162c9eb2ec7920f69c3ba0e`.
The revised aggregation, locally checked with BusyBox before request
0146, checked the boot ID, start tick and argument vector, then summed
the mapping fields on the host. It returned only numerical groups.

| 18:46:04 device UTC | Regions | Mapped KiB | RSS KiB | PSS KiB |
| --- | ---: | ---: | ---: | ---: |
| Large anonymous | 1 | 1,310,720 | 257,456 | 257,456 |
| Executable anonymous | 1 | 8,192 | 8,192 | 8,192 |
| Remaining anonymous | 33 | 118,984 | 8,956 | 8,956 |
| Graphics file names | 36 | 25,680 | 18,076 | 18,076 |
| Remainder | 104 | 83,956 | 74,512 | 70,514 |
| **Process sums** | **175** | **1,547,532** | **367,192** | **363,194** |

SHA-256 of the entire 195-byte marked response, including CRLF,
`3c5dc8c1bdabae9c753173e27d7086737bf06f2f6d8e1e06dc0c3965b93ef040`.
The mappings were read sequentially. The table is a process view.

* One unnamed non-executable region meets the 1,280 MiB threshold and
  matches the exact allocation in [replay_installed1280.c](https://github.com/Garyu-tt/skrillex/blob/19768100914f53e569cf37faef57a68dd1af2186/tools/linux/replay_installed1280.c#L113-L145).
  The resident 251.42 MiB is a proxy for touched guest RAM. It cannot
  separate the guest kernel, cache, shared pages and user processes.
* The anonymous executable mapping matches the 8 MiB code arena size.
  Translator metadata, heap and stacks may appear elsewhere. Keep
  attribution provisional until the allocator identifies each region.
* The graphics group matches names containing libEGL, libGLES, libGLX,
  libvirgl, libnvidia, libdrm or libepoxy. No /dev group was reported.
  This leaves driver-private allocations, shared GPU buffers, backing
  shadows, page tables and pinned surfaces unquantified. The shared
  [memory policy](A57-MEMORY.md) calls for unique resource accounting.
  Adding the entire table to total system use would double count it.
