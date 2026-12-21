# G10 ended at the replay call limit

The physical Switch Lite run lasted 21,063 seconds from 00:19:34 to
06:10:37 UTC on 21 December 2026. The guest retired 11,060,846,523
instructions in 1,650,000 calls. The engine reported status 6, the shell
recorded status 3, and the final accounting and overflow flags were clear.
The instruction ceiling was 12,000,000,000. The call limit was reached
first. There was no new unsupported instruction to fix.

## Display outcome

The [ready response](G10-READY-0323.md) and [authenticated client result](G10-CLIENT-0409.md)
were retained. The [five resource flushes and two disables](G10-RESOURCE-0427.md)
preceded delivery of the sole capture request. The presenter logged the
request after frame 1,659 when it processed the final reset. Frame 1,660
was a clear with no resource and no readback. The capture ended with
`closed_without_resource` and code 125. No pixels were exported. The
presenter closed successfully with 1,654 resource, one cursor and five
clear presentations. These counts cannot establish a visible xmessage.

The [physical console photo check](handheld/console/) confirms the wide
orientation for boot text. The [separate kernel measurement](https://github.com/Garyu-tt/skrillex/commit/496d8bd2d9c4ec2446e308b218443a2e70edaa19)
identified repeated idle waits in the interval after the disable. Nothing
in the receipts identifies the cause of the disable. KWin, Plasma Wayland
and a guest hardware renderer remain unverified.

## Audit

The final proof was acquired at 06:11:25.817059 UTC. All 23 retained
snapshots were reviewed against the same immutable prefix chain. The
reader checked the terminal status, end time and completion record twice,
plus the last runner, serial and memory logs. The 703 memory samples
end at a resident high-water mark of 371,240 KiB for the runner.

| Independent receipt | SHA-256 |
| --- | --- |
| Final snapshot | `085c144654115f080a033f29752598f3358ce9cd69068c5ac84bce452effacda` |
| Final request inventory | `28e982e3b30fbd2f8ed7bf54284054949386e9d84d3a5a101692b97d12c998ed` |
| 23-pair index and four configurations | `ef58da66c2c37dc06e6d947587fcd413d1608c064fbec0df7e15afdcce20d271` |
| Closure input file | `d9ea3cb951138d924f9a3d1c7c8cf7e48ee437c5d06c4269ba3d6f3a0d6e51fb` |
| [Verified metadata](g10-closure.json) | `dd4356291410fbfe40e85fe70690b7fae478cf67e5d32f99331e4d57efeba628` |

The [reader instructions](G10-CLOSURE-CHECK.md) describe the independent
inputs. The receipt contains no image, raw terminal stream or authentication
material. File validation alone makes no assertion about current process
liveness. The next diagnostic must check ownership, free memory and the
absence of the previous runner, supervisor and sampler on the same host.
