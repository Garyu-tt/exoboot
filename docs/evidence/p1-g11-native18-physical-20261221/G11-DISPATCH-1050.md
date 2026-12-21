# G11 Xorg supervisor response

At 10:50:16.239733 UTC on 21 December 2026 the full serial prefix
contained the [verified setup and six manifest responses](echo/),
one exact supervisor dispatch marker, and a fresh prompt. The
original reader verified this snapshot against the prompt, readiness
and manifest checkpoints. Zero status responses were present at this
point. This qualifies the dispatch alone. A later guest status response,
an authenticated client, a resource update, a validated readback and
a panel observation are separate milestones.

| Retained input | SHA-256 |
| --- | --- |
| Snapshot | `fecdcdc8ff33998f0bd90d959bc13331eb8f5d78166ee1ab5d7b332ea2661c93` |
| Request record | `cb8dc33023d3f8c1c9cf07f369565b64b4ee1903b299ad6d137f850f8f4412a3` |
| Serial, 68,401 bytes | `e148107ba68d6d3f9744da865e71a1c118772ee0053340cd2ba52020ef84bd9e` |
| Runner, 9,423,674 bytes | `c4cc3ebfbb6890e1ee17f1e66ccb6b3c391859e7dd316f01eb38e9cdb7c8dabc` |
| Manifest configuration | `2b42a3f4c1103debd004f40f3f91c61ffe18eb2a30475ea99b4d1064696e019e` |

## Paired observations

1,089 complete pairs ended at 8,716,277,512 retired instructions,
1,139,067 calls and 15,505,922,742,626 elapsed ns. The G11 primary was
still resource 2. Producer and consumer reached 15,952 in the full
prefix. No cursor or readback was present.

[The same parser](https://github.com/Garyu-tt/skrillex/blob/93fa16672095dbc9dfcb6b679ea638990ec6f5a9/docs/evidence/p1-g11-console-20261221/console.py)
checked both retained manifest prefixes by hash inside the longer
dispatch files. For the [G10 dispatch](../p1-g10-native18-physical-20261221/G10-DISPATCH-0230.md)
the longer runner digest is
`c8f428c28c6eee5fe54706b0a03b4d4de30358488e21e089bcd9e6bde93e2e3e`.
Run parse on each complete dispatch file, then interval on its rows
using the pair indices in the table. These cuts describe elapsed work
between non-atomic observations with different timing.

| Counter from the manifest observation | G10, pairs 455 to 580 | G11, pairs 968 to 1089 |
| --- | ---: | ---: |
| Retired instructions | 1,000,510,522 | 968,476,669 |
| Runner calls | 123,037 | 119,093 |
| Elapsed ns | 1,920,681,295,309 | 1,855,006,330,803 |
| Fixed lookups | 420,142,851 | 404,655,248 |
| Fixed misses | 196,131,517 | 188,434,238 |
| PC mismatch | 192,906,332 | 185,206,790 |
| Emitter calls | 199,325,645 | 191,621,683 |
| Overflow retries | 3,200,704 | 3,193,842 |
| Presentations between paired endpoints | 504 | 488 |
| HALTED samples | 0 | 0 |

At dispatch G11 had 3,283,722,488 instructions and 510,933 calls
remaining. The [G10 interval](../p1-g10-native18-physical-20261221/intervals/)
from its dispatch checkpoint to the first post-client resource flush
spanned 3,305,581,740 to 3,313,587,274 instructions. That history
includes three status requests that preceded readiness. Their individual
cost is unknown. A new primary scanout and flush can indicate when to
request status. Neither can establish the server response.
