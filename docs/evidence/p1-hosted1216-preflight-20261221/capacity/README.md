# Separate 1,216 MiB capacity check for a future installed session

The [standalone AWK program](stock_installed1216.awk) consumes one
complete, immutable meminfo snapshot on stdin. The rule has 4,421 bytes
and SHA-256 `89f5e6456cf9878dac2a42b3a9c39623ee8e7b73eb4224393737e66c2453ad4d`.
It has no device, transfer or launch action. Every receipt contains
`launch_authorized=0`. Keep the [1,280 MiB contract](../../p1-stock-installed1280-preflight-20261220/BUSYBOX.md)
for its own runtime. The rules reject each other's RAM value and use
different receipt names.

| Phase | Required MemFree minus CmaFree, KiB | Margin at the old G11 snapshot, KiB |
| --- | ---: | ---: |
| prestage | 1,875,968 | +49,880 |
| poststage | 1,843,200 | +82,648 |

Each margin uses the same historical 1,925,848 KiB as a sensitivity
check. Both values will change as more files are retained. The second
row models no further transfers. A physical decision would need a new
reading for each phase, including every check immediately before use.

## Accounting and receipt

Charge 1,216 MiB guest, 128 COW, 8 backend, 128 host, 8 capture, 16
evidence and 16 mapping. The larger of 280 MiB at startup and 24 MiB
steady plus 256 MiB GPU shadows brings the total to 1,800 MiB.
The original three inputs, decoder, core and 13,603,432 bytes of slack
remain in the startup calculation. Add 32 MiB before transfer.
The measured [ELF](../observed/README.md) would occupy 164 pages of
4 KiB. Count 4,866,048 bytes including 4 MiB working space if it is
the only transfer. Additional concurrent files, controls, archives,
encodings and copies must each be rounded and charged independently.
No credit is taken for caches, previous files or free CMA.

Follow the six-argument shell contract linked above with the new rule
and only `guest_mib=1216` changed in the awk parameters. Expect
`stock_installed1216_v1`. Accept the arithmetic only on exit 0 with
one complete line, empty stderr, all verified fields, the exact
expected phase and a matching independent calculation. Exit 3 means
a shortfall, exit 2 invalid input. All other results must fail closed.

## Local validation

Use the original pinned x86-64 BusyBox and musl loader described in
the previous contract. Set G06_BUSYBOX and G06_MUSL to absolute paths.
Execute from this directory.

```sh
python3 -IB test_capacity1216.py -q
python3 -IBO test_capacity1216.py -q
```

All five tests passed in both modes. They check the exact delta from
the previous rule, both floors, zero and full CMA, four KiB on either
side, the two distinct receipts, wrong layouts, reserve changes, swap,
corrupt input and missing parameters. Both policies run against the
same artificial memory rows. These tests do not measure graphics
driver allocations, the number of GPU entries, working set or COW
growth during Plasma startup. They confer no transfer permission.
