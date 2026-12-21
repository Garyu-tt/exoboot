# G09 Native17 terminal observation, 20 December 2026

G09 ran on the physical Switch Lite from 19:30:40 through 23:26:16 UTC
on the existing host boot. It stopped on an unsupported guest instruction
with runner status 5 and raw status 3 after **7,939,713,942** retired
instructions and 989,390 calls. The code fingerprint was complete.

| Field | Observation |
| --- | --- |
| RIP | `00007ec001ceec44` |
| First byte | `66` |
| SHA-256, 15-byte window | `f1b30103c93d35a34e8fca8c0d0a136fafaa9d2cd879dae1cd63bc1070862da1` |
| Elapsed ns | 14,133,737,433,307 |
| Terminal snapshot | `ea3cb43074ce8b0d4ca2628a259046cbd7ad496b63711336b1a4a9b76d6cc872` |
| Independent index of 27 observations | `ed4b8e37d03bea74af9f7bd58401b7dbc913d58bed559f547d7c0e1b48d0fbc0` |
| Verification input pinset | `a058bf9d62a238c1c80a4f969d4fb1c4b92098a1a17ac3b84640976d4c914aa8` |
| [Closure report](g09-closure.json) | `37d9f179c1bb887e1cc61c00b986ca185fef836c0eafd815e64e1af0eebaaae3` |

The [closure checker](verify_g09_closed.py) replayed 684 requests,
confirmed three terminal rereads and verified the retained Xorg transcript
with five completed status responses, READY and [authenticated
xdpyinfo](G09-CLIENT-2314.md) on display 0. There are 992 matched runtime
and fixed-cache samples including the final one. The 472 host samples
had a maximum 30.01 s gap, minimum general headroom 1,661,960 KiB and
peak process high-water mark 323,900 KiB. Disk reads totaled 97,633,280
bytes and writes zero.

The last guest resource remained at producer 1688. The only later swap,
1689, was the reset clear. Final counts were 1,685 resource presentations,
one cursor redraw and three clears. The capture was never requested,
with zero readbacks and close stage `closed_without_resource`. The
[handheld photo](handheld/README.md) contains no readable guest window
marker. Execution of xmessage, optical orientation, application renderer
and Plasma remain unverified.

The host recorded seven contexts created and destroyed, 3,425 fences
and 3,429 commands with zero rejection or backend failure. Those totals
do not establish application 3D acceleration. The final cache counters
are 3,531,731,277 lookups, 1,464,707,875 misses and 1,451,254,981 PC
mismatches. The closure review concerns retained records only. Current
process ownership and available RAM must be checked separately before
any new physical run.
