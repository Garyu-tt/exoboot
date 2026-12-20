# G07 original Xorg help and completed readiness

On the same physical Switch Lite as the [driver run](G07-DRIVER-1154.md),
the original Ubuntu x86-64 Xorg help command returned **status 0** on
20 December 2026. The guest record was verified independently of both
the input sender and its echo. No server, authenticated client or
desktop is claimed here.

## Guest evidence in order

* At 12:09:19.231988 UTC the [reader](G07-PROOFS.md) verified the
  original first prompt, the complete readiness echo, four successful
  diagnostic file checks, the run-specific guest begin marker and all
  six expected device rows. The block device reported 6,291,456 sectors
  and read-only state. The first mode on connected card0-Virtual-1
  was 1280 by 720. The kernel mounted the original vda ext4 root
  read-only without a journal at guest second 283.238131.
  This prefix contained 330 complete runtime pairs through
  2,641,254,410 retired instructions and 328,113 calls.
* At 12:29:35 UTC all six original file records matched the expected
  sizes and SHA-256 digests, in order. Those were Xorg, modesetting,
  glamoregl, xmessage, xdpyinfo and xauth.
* At 12:32:33 UTC both streams ended with a successful status.
  At 12:33:24 the guest completion marker was present without the
  required returned prompt. Neither observation triggered a command.
* At 12:33:28.045206 UTC the prompt was back. The two earlier private
  anchors and all subsequent bytes passed the full readiness check.
  stdout contained zero bytes. stderr contained 6,666 bytes with
  SHA-256 `0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
  The guest reported that the server had not been started and the
  original root was still read-only.

The final prefix covered 427 complete counter pairs, 3,417,636,996
instructions and 423,790 calls. Cache lookups totaled 1,479,603,696
with 666,443,180 prefix hits, 305,707,794 full hits and 507,452,722
misses. Host producer and consumer were at 718 with 716 resource frames
and two clears. These host console counters cannot establish client output.

| Private input | SHA-256 |
| --- | --- |
| Read-only mount snapshot | `84da7348a64134be6a7247de2d22a076b8b8ffbf81af83ca29e48140c5365f97` |
| Ready snapshot with prompt | `faeb7edcdb3fd5153a4f2e020295f7d631397087686a2da63b43eb75b0285405` |
| 66,826-byte guest log | `49c98e6e7b6edeae5ebc11b5e101b52506d40745bf8f733379ff09396d7c5fab` |
| 2,384,546-byte runner log | `895fe1ec050f76cc426a5290e28aa0c1e059c7b6a4d0d59adbe09e47b07ef676` |

Host observation 0099 independently matched the boot, runner 32224,
parent 31336, tick 21733743, full argument vector, prompt and guest
log digest. The input FIFO was empty with fds 8 and 0 held by the same
two owners. Only the prior readiness receipt existed. The one-shot
sender accepted xsetup in command 0100 at 12:34:01 UTC, with stable
identity and status zero. Its later guest response requires a
separate check.
