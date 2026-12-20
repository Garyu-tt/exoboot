# G04 physical driver and first prompt, 2026-12-20 UTC

Same Switch Lite boot and Native12 runner as [the launch](G04-START-0108.md).
All time-stamped snapshots below are separate observer reads.

The guest kernel printed soft lockups during its page checks at 152.681107
and 200.681421 seconds of guest time (26 and 23 seconds). It progressed
unaided. The second W+X check passed at 210.141147, followed by /init at
210.154826. Both original modules passed their checksums and insertions.
At 223.902442 fb0 was virtio_gpudrmfb. The observed device was
`/sys/devices/virtio-mmio-cmdline/virtio-mmio.1/virtio1` with virtio_gpu,
card0 and renderD128. Virtual-1 was connected and listed 1280x720 first.
VirGL was advertised with two capsets.

## Before guest input

The two reads at 02:02:19 and 02:02:24 contained the driver pass and
end markers. The 02:02:29 read added exactly 24 bytes including the
shell prompt and terminal position query. The [prefix checker](verify_g04_prefix.py)
passed with `--first-prompt` on `proof-20261220T020229.522240Z`. The
three logs in 14 observations through this point were exact byte
prefixes of the corresponding files at the prompt.

| Private record | Bytes | SHA-256 |
| --- | ---: | --- |
| Last serial without prompt | 54340 | c8b1701575ac95ba2be4ff42a77f097a9b47215bc9ce5e9e1e5b9ea74896564b |
| Prompt serial.log | 54364 | d70ac6d4eb5d7f31f9af2e5a57f8df8d39c707b813f352eabd54b6e9454aba89 |
| Prompt runner.log | 1294647 | 900cf169fbeed564a005c8ddf5d7c605589c82e8b2cd65c8b224c7534b23546f |
| Prompt snapshot.json | — | a845840787d7486addf3ac0f153c4dddb26277185aa7e3172fd325ca066619b2 |

All 278 complete samples had increasing counters and no accounting
fault. The last reported 2225030958 retired instructions and 276580
calls at 3219715423928 runner nanoseconds. Presenter counters agreed
for frames 1 through 45, including two clears and 43 resource frames.

## One manual delivery

0050 verified the boot, live runner 6359, tick 18172235, parent 5753,
matching argument vector, exact prompt size and hash, and only the
expected two open FIFO descriptors. No previous delivery was present.
The guarded host queue recorded 0051 once at 02:02:48 UTC. The readiness
writer returned zero with unchanged owner identity. At 02:04:18 the
serial extension matched the 785-byte payload after removing terminal
wrapping and normalizing CRLF. Its SHA-256 was
`c9e37951b858c2832830ef71b0c7157b53fefb84779083977049c1e4b05cb191`.

This records an echo. Successful readiness requires separate output
from the guest, including verified Xorg help and completion. No X
server, guest renderer, physical panel or desktop claim. Do not send
readiness again.
