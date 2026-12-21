# Physical G10 Xorg dispatch and first status response

At 02:30:57 UTC on 21 December 2026 the stock diagnostic guest on
Switch Lite reported G02_XORG_START_DISPATCHED and returned a full
prompt. The [six manifest replies](G10-READINESS-0158.md) preceded the
dispatch by a separate interval. Between those observations, at
02:18:39, the serial stream was still 68,392 bytes while the guest had
retired 4,274,061,298 instructions.

The dispatch added 179 bytes. The [phase verifier](verify_g10_xorg.py)
matched the original marker, run identity, six replies, zero polls and
the explicit false readiness and frame flags. At 02:31:17 a separate
physical check confirmed the same runner, parent, argument vector, two
exclusive FIFO endpoints and three delivery records against the
68,571-byte prefix. The presenter had reached frame 1,526.

One status request followed. At 02:35:12 the [reader](verify_physical_g10.py)
verified the 420-byte normalized echo, begin and end markers and the
next prompt. There were **zero body lines**. The first status response
cannot establish Xorg readiness, a connected client, an application
frame, Plasma or guest hardware acceleration.

## Runtime by observation interval

The [timeline replay](g10_timeline_02.py) verified all 14 ordered snapshots,
including unchanged earlier log prefixes and the four retained milestones.
The 595 paired samples ended at 4,762,313,926 retired instructions,
590,017 calls and 8,126,153,910,078 elapsed ns. Among 272 memory samples
the peak reported process high water mark was 205,200 KiB, minimum free
memory outside CMA was 1,768,656 KiB and maximum gap was 30.01 seconds.

The first row starts with zero counters. Each subsequent row subtracts
the preceding row's cumulative counters at the last complete pair.
The time is the runtime clock. Milestones select observations and may
lag their guest events. Each window includes concurrent OS work, the
display path and any time spent between commands. Rates here describe
different workloads in a single Native18 run.

| End observation | Pair | Retired in window | Elapsed ns | Instructions/s | Misses / lookups | PC / misses |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Driver prompt | 273 | 2,185,051,763 | 3,146,681,641,040 | 694,399 | 27.957% | 99.404% |
| Read-only mount | 330 | 456,209,255 | 889,011,620,338 | 513,165 | 47.347% | 98.733% |
| Xorg help complete | 430 | 800,373,766 | 1,498,102,077,449 | 534,258 | 45.051% | 97.830% |
| Manifest replies | 455 | 200,098,258 | 416,336,313,383 | 480,617 | 50.574% | 99.653% |
| Supervisor dispatch | 580 | 1,000,510,522 | 1,920,681,295,309 | 520,914 | 46.682% | 98.356% |
| First status response | 595 | 120,070,362 | 255,340,962,559 | 470,235 | 52.918% | 99.846% |

| Pair | Lookups | Misses | PC mismatch | Emitter calls | Overflow retries | Final producer |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 273 | 968,526,892 | 270,771,249 | 269,157,858 | 272,315,599 | 1,545,709 | 64 |
| 330 | 197,486,248 | 93,504,077 | 92,319,737 | 94,671,914 | 1,170,995 | 350 |
| 430 | 324,924,509 | 146,381,048 | 143,205,015 | 149,523,723 | 3,146,988 | 786 |
| 455 | 93,623,004 | 47,349,084 | 47,184,864 | 47,506,966 | 159,497 | 1,016 |
| 580 | 420,142,851 | 196,131,517 | 192,906,332 | 199,325,645 | 3,200,704 | 1,520 |
| 595 | 56,831,636 | 30,074,069 | 30,027,730 | 30,116,839 | 43,667 | 1,580 |

Only the final column in the second table is cumulative, apart from the
pair number. Producer values come from the separate
[frame sequence check](verify_g10_client_interval.py). The manifest to
dispatch window alone incurred 192,906,332 PC mismatches in 420,142,851
lookups. Counters do not identify which addresses collided, the cost
of each miss or a speedup from any particular replacement policy.

## Private evidence digests

| Observation | Serial bytes | Snapshot SHA-256 |
| --- | ---: | --- |
| 02:18:39.111316 | 68,392 | `4204eb0b4f17eb63dd620085aca164d6b238d5f1440d9f3d06249f6e714e5582` |
| 02:30:57.533291 | 68,571 | `c95a5d4b170fef42bc73c2fd0a9c8b015e6c2f0175b9a5e8fa3ce33478920033` |
| 02:35:12.740079 | 69,065 | `efa5ab46d34bb397399d6ca7a05f181f10a2c3bad694702127f9e8ec6d5906af` |

* Dispatch serial SHA-256 `387da1fce535fe083989d5fdeda69b0338e9b3a53f0ebf8199eb52f6be36a77f`
* First response serial SHA-256 `440256e04274015e82e68b043cd0ebcf7f99a08b3d6e63b46b57cb51e296e2d1`
* Ordered snapshot chain `d79adc5a5cdb04ed10acc17c1c3e2d932c338ba920c88b08228892d402feda56`
* Four configurations and 14 snapshot/request pairs, separate index
  `c9466782d0eef803223ccfca8898fbe72e095853ffe0de687e2b19bf05530ef0`

No transport payloads, unfiltered Xorg output, guest authorizations
or photographs are published.
