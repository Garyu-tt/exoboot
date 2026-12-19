# Physical S34: original Ubuntu initramfs script executing

On 2026-12-19 at 00:50:43 UTC, the existing physical Switch S34/native06
continued beyond the previous S33 kernel page-fault stop. The retained
observation reports 2,226,972,931 retired instructions, 278,925 calls and RIP
`000072f8b6d3a437` in the user address range. Both kernel W+X checks passed.
The serial log contains:

```text
[  227.777928] x86/mm: Checked W+X mappings: passed, no W+X pages found.
[  227.789198] Run /init as init process
Loading, please wait...
```

The last line comes from the body of the original `/init` script, not from
the kernel's exec announcement. An independent read parsed the exact expanded
CPIO input (SHA256 `fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874`)
without extracting or changing files. Its sole regular `init` member has
7,682 bytes, SHA256
`26f5f5a706dd766158c01c7a9f4c75814a77519e9a4f7489a3cf8cf6312e8aef`.
Line 34 echoes that text after the kernel command-line parsing branch and
before the devtmpfs mount at line 40. `original-init-binding.json` records the
CPIO member offsets, mode, ownership and hashes. The reported RIP itself is
not attributed to a particular ELF instruction by this source lookup.

S33 had stopped in `__put_user_8+0xd` with a runner page fault after
2,211,316,985 retired instructions. Native06 carries the already-qualified
page-fault continuation fix. This observation establishes new physical
execution beyond that blocker and into the original initramfs userspace.
It does not yet establish rootfs handover, systemd, a desktop, KDE or an
application frame.

The run was left untouched: boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, PID 31202, starttime 8978916,
runtime SHA256
`4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d`.
No raw exit status or end record was observed. No restart, guest input,
capture signal, USB reconfiguration or A-slot/common IPL/SD write occurred.

The existing bounded HTTP observer supplied the twelve raw files included
here. They retain request offsets, header checks, before/after identity
records, original serial bytes and progress/memory tails. The tails are
separate non-atomic reads, so their final bytes need not share one exact
instruction boundary. Original observation files were unchanged by copying.

The 16,116-byte retained archive is
`p0/p1-s34-userspace-643a-01/s34-userspace-observation-54.tar.gz` on the laptop,
SHA256 `cbe3f352320324839c4cd76e87b46c5a200db8084bdfc41cc6e411af0af7aa33`.
The local copy was verified before extracting these ordinary files.
`receipt.json` contains their individual sizes and hashes. The source
observation remains under the existing S34 observation loop at
`observations/20261219T005043.068075Z-46aec5c2`.
