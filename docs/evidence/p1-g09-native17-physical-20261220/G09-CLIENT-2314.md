# G09 stock Ubuntu Xorg client on the physical Switch Lite

The [ready session](G09-READY-2231.md) accepted the single client
delivery from 22:32:35 UTC on 20 December 2026. A complete guest response
was observed by 23:14:43 UTC. The [interval verifier](verify_g09_client_interval.py)
accepted the following three separate snapshots in order. All three are
non-atomic and have the same G09 owner digest.

| UTC on 20 Dec | Observation | SHA-256 |
| --- | --- | --- |
| 22:31:48.334700 | Ready prompt, producer 1688 | `d845028866d5cf1fe32fc7465f6c188b864af06b32ce55b3b33fc27977128373` |
| 23:14:51.149053 | Authenticated client | `7197380d05330d54a1e23a1037eb404e340ec545c0d578c9c19586731b28500a` |
| 23:14:53.052602 | Separate boundary, producer 1688 | `bdac36bb62dc6f993a833b070dafd19b7733d02dec83930eb34eaaabdbeb5e6e` |

The verifier recognized all 576 bytes of the input, six manifest checks
and the actual guest response. The unmodified Ubuntu **xdpyinfo returned
0** on display 0, VT 2. The script reported dispatch of the xmessage
supervisor. It has not yet established a mapped window. Both later
90,949-byte serial prefixes have SHA-256
`b2ccc8266d754175284670489db3984401a2ebf633dd5777f54a980264b7ddbf`.
No raw guest logs or authentication data are published.

At the separate boundary the last resource producer was still 1688.
The next evidence step requires a new resource after this boundary
and a later successful readback. A cursor update, a reset or another
observation of the same frame will not qualify. No physical orientation,
application image, guest 3D or KDE result follows from this client step.

## Physical counters

The [timeline](g09_timeline_02.py) accepted 25 windows, 950 progress and
cache sample pairs, and 449 memory samples. At elapsed time
13,438,636,338,311 ns it reported 7,603,710,467 retired instructions and
947,887 calls. Sampled process high water reached 323,900 KiB and minimum
general memory headroom was 1,664,624 KiB. The longest gap was 30.01 s.

From READY to the boundary, 1,328,677,702 instructions retired over
2,585.021 seconds of runtime counters, about 513,991 instructions/s.
This interval includes time awaiting delivery and the work of the X server.
It had 578,243,118 lookups, 281,188,273 misses, 277,808,504 PC mismatches
and 284,515,010 emitter calls. PC mismatches accounted for 98.80% of
misses. These are measurements of one physical interval.

| Check | SHA-256 |
| --- | --- |
| Boundary runner prefix, 6,306,768 bytes | `20b6fdaaac1c505c0cf73176616aa53ef9fe2d267760fba3e0e23682c801fa3d` |
| Local ordered snapshot and request index | `c0cfb82fa2b4320d986870ad224233e9d8a182c8390717fdd7094a36e62c7ce8` |
| Timeline chain | `e318563c7b398b5a2144aecb20330dba6e0915f2ac92d087875daedc38ff7d05` |

The [separate virtual output build](../p1-hoag-display-20261221/virtual/README.md)
was tested locally. G09 retains the measured 720×1280 EGL output,
1280×720 virtual mode and 90° presentation for this observation.
