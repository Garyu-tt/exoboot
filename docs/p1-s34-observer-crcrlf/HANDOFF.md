# Preserve CRCRLF serial records in S34 summaries

The saved S34 serial stream contains the complete record
`Starting systemd-udevd version 255.4-1ubuntu8.19\r\r\n`. The observer retained
and hashed its raw bytes, but omitted its text from `result.serial_tail`.
`bytes.splitlines(keepends=True)` split this into `message\r` and `\r\n`;
filtering for chunks ending in LF discarded the message and retained a blank.

The correction splits only at LF, discards the final unterminated fragment,
retains the conservative first-fragment discard for nonzero range offsets,
and then decodes and removes trailing CR bytes. Network requests, identity
checks, limits, raw files and their hashes remain unchanged.
The fresh-loop source pin in `s34_observation_loop.py` now matches the corrected
observer. Its 60-second interval, 120-call limit and 7200-second wall limit are
unchanged; existing running copies are not updated.

## Witness and verification

Base: `b3ad8c53a789330e98324e20f7ce57270c220bee`. Two tests were added to the
existing in-memory observer suite before changing production code. The real
udevd message with its actual CRCRLF ending disappeared from the synthetic
observation summary. Four delimiter subcases also reproduced the loss.
`before.stderr` retains all five failures.

The same suite passes all **22 tests** after correction, including ten new
delimiter subcases: LF, CRLF, CRCRLF, trailing partial records, nonzero offsets,
empty input, blank records and invalid UTF-8 escaped as before. The observation
test checks both the corrected summary and exact preserved raw bytes. Existing
protocol, identity, range, error and preservation controls run unchanged.
`qualification.json` seals the source, test and before/after logs.

The focused suite command was `python3 -B tests/s34_http_observer.py`; its
transport is in memory. An offline AST check also verified the fresh-loop
source pin and unchanged timing constants without importing or running the
loop. No socket, HTTP, USB or guest operation occurred. The existing WSL observer
and its outputs were not modified or restarted. A coordinator can adopt this
source independently without relabeling old summaries as regenerated output.

## Evidence that exposed the omission

Read-only inspection used ten already saved observations, 00:50:43 through
00:59:42 UTC, under laptop WSL:

`/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-s34-stage-bbd0941-01/observation-loop-01/observations/`

All saved request-body hashes were checked. The first directory was
`20261219T005043.068075Z-46aec5c2`; the last was
`20261219T005942.980629Z-19f0232a`. At
`20261219T005343.090615Z-341afb32`, the serial file grew from 26017 to 26068
bytes. The old prefix remained identical and the only append was the 51-byte
udevd record above. The resulting serial SHA256 is
`9474b5a2fae34f2a199ef466ca836189ae8100cc897dfd4aa2e11ef006457c3f`.

The existing original initrd `usr/lib/systemd/systemd-udevd` contains the exact
full message at file offset 1047024. That ELF is 1443632 bytes, SHA256
`f887caff5c4e48a561aaf3959ffaee7f16361d562658350fd1a04168116234f2`.
Its preserved path is under
`/srv/mirbi/memory/projects/p1-proshka-20261218/ubuntu-fault-01/initrd/`.
The original `/init` invokes `/scripts/init-top` at line 264; its udev script
starts the daemon at line 24, triggers subsystems/devices at lines 26/27 and
then calls `udevadm settle` at line 28. This connects the new serial evidence
to initramfs startup; it does not prove settle completion or a root mount.

During this saved interval, retirement grew from 2226972931 to 2431185602 and
calls from 278925 to 304078. All 41 sampled progress RIPs differed, including
user addresses and kernel syscall, allocation, descriptor, mount and kernfs
paths. No single unchanged sampled PC or terminal record established a stuck
loop. Sparse samples cannot rule out a higher-level loop or identify the
currently executing shell command. KDE and graphical guest acceptance remain
unproven.
