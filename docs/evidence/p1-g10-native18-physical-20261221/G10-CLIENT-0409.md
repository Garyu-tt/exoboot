# Physical G10 X11 client on display 0

Ubuntu's original **xdpyinfo returned 0 on display 0, VT 2**. The guest
also reported dispatch of the xmessage supervisor. The [interval reader](verify_g10_client_interval.py)
verified the one normalized 576-byte command, all six manifest responses
and the actual client record against the same G10 owner as the
[ready observation](G10-READY-0323.md).

The command was delivered on 21 December 2026 at 03:24:39 UTC.
At 03:40:50 the observer still had just the command echo and six
manifest responses after the preceding prompt. That observation had
32,008 bytes of overlap with the sealed 81,341-byte prefix and
760 additional bytes. The authenticated response and returned prompt
followed later. Both post-dispatch observations have the same 82,321-byte
serial prefix with SHA-256 `60ebaf870b55fe35fd51d57022c587e509c70d904b6a379907677dc00dbfa037`.

| UTC | Independent observation | Snapshot SHA-256 |
| --- | --- | --- |
| 03:23:54.729342 | Ready, producer 1652 | `2fe6465384a6102b2aa716f5ed08e2784335a4a55ec3101437a23341ba1ad08f` |
| 04:09:03.722696 | Authenticated client | `0d9db794ee2c277baf5618bdd562c37f4f5e376f8b88068f28be0771a00334c2` |
| 04:09:29.588366 | Post-client boundary, producer 1652 | `7fe29771288bbd117f8286d3ff1406da8aadc0a202eee4eaa149cb532d885759` |

The runner and serial reads within a snapshot are non-atomic. Only the
later separate boundary qualifies for the next comparison. Its last
resource producer was still 1652. The independent index of 19 snapshots
and four configurations has SHA-256
`0b5e9a46c53117654d8cd4561a73359c68e0e238a1313ddc68a59b51af7dac09`.

A resource above that boundary is needed before requesting one readback.
A subsequent scanout or flush must provide the captured image. This
checkpoint includes no capture request. The [guest script](guest-output/README.md)
sends the xmessage result to a private RAM file. The dispatch record
alone says nothing about a visible window, application exit, the panel
orientation in X11, desktop readiness or the guest renderer.
