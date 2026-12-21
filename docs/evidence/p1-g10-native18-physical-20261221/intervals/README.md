# G10 Xorg and presentation intervals

**Between the new primary scanout and the first flush after the confirmed X11 client boundary, the runner retired 1,760,863,110 to 1,776,868,669 instructions.** That interval comprised 221,805 to 224,112 runner calls and 3,580.080 to 3,613.187 seconds of runner time. It includes a status exchange, X11 work, other guest execution and delays between commands. This one historical run gives no bound on a future run.

## Reproduce the arithmetic

Use Python 3.9 or later. These checks use only the files here.

~~~sh
sha256sum --quiet -c SHA256SUMS
python3 -IB test_margin.py
python3 -IBO test_margin.py
python3 -IB margin.py | cmp - result.json
~~~

The 25 rows in `cuts.csv` are cumulative counts from the closed G10 Native18 observation. Pair numbers are one-based. Each pair is a complete runtime record followed by matching cache statistics. For a presenter event between pairs i and i+1, the bounds are those two cumulative rows. For an observation milestone the cut is the last complete pair in that observation. Subtract the latest start from the earliest end, then the earliest start from the latest end. The counts bracket events in record order. Milestone observations can lag guest activity and were not atomic with the runtime records. Times are rounded to the nearest millisecond **before** subtraction. A difference may vary by one millisecond from a difference rounded afterward.

| Event or milestone | Pair or bracket | Interpretation |
|---|---:|---|
| Producer 939 | 441–442 | Last reported owner check before sending the start command |
| Six manifest responses | 455 | Supervisor dispatch still pending |
| Supervisor dispatch | 580 | First poll had yet to return |
| Polls 1, 2, 3 | 595, 633, 720 | None confirmed READY |
| Producer 1649 | 613–614 | Flush on the earlier primary, resource 2 |
| Producer 1650 | 754–755 | Cursor 5 with the earlier primary still selected |
| Producers 1651, 1652 | 772–773 | New primary, resource 4, scanout and flush |
| Fourth poll | 780 | READY and returned prompt verified |
| Client and independent later boundary | 949, 951 | Authenticated xdpyinfo and subsequent producer boundary |
| Producers 1653 and 1657 | 993–994 and 1001–1002 | First and last of five later primary flushes |
| Producer 1658 | 1002–1003 | First disable |

The new primary followed the cursor by 136,067,782–152,073,630 instructions, or 316.231–350.642 seconds. After the first post-client flush only 64,039,475–80,049,403 instructions elapsed before the first disable. No exported pixels established which window, if any, was visible. Neither the resource number nor the cursor is a readiness test.

The first three poll accounting windows are pairs 581–595, 623–633 and 709–720. The first starts immediately before producer 1526, seen before the request. The latter two start at the last complete pairs in observations preceding the reported deliveries. Together those windows contain 280,135,327 retired instructions, 34,792 calls and 601.174 seconds. This is concurrent work across the windows. The marginal cost of polling is unknown. The start-command sensitivity calculation uses pairs 441–456 as alternative anchors because exact delivery counters are unavailable.

## Provenance and optional cross-check

The public Exoboot evidence group `p1-g10-native18-physical-20261221` documents the milestones in G10-READINESS-0158, G10-DISPATCH-0230, G10-READY-0323, G10-CLIENT-0409, G10-RESOURCE-0427 and G10-CLOSED-0610. The CSV discloses additional numeric cuts. They are sufficient to recompute the interval arithmetic. The public milestone descriptions do not independently reconstruct every cut.

A reviewer with the closed terminal runner file may also supply that single file explicitly.

~~~sh
python3 -IB margin.py --verify-source "$FILE" | cmp - result.json
~~~

The independent source check passed with Python in both normal and optimized modes. Both produced the same report as the public CSV calculation, SHA-256 `8379b45db942d8bde34b7d90aea12ea0e58cae2286c7f131036e59cc2937581a`.

The optional check requires the 9,867,600-byte source identified by the public closure SHA-256 `209bf80ace7873cf9d4368fa93ca249fb7ead440096df71fe5ed6373e4194d02`. It checks all 1,382 pairs, the final totals, the selected cumulative values, the 1,660 producer and consumer positions and nine presenter markers. It cannot prove the independent command deliveries or associate observation times with guest activity. No source lines are exported. The public tests use synthetic records for this optional check. The tool performs no acquisition, dispatch or interaction with a running system.
