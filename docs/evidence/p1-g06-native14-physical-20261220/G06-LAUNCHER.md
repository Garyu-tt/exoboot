# Offline launch controls for G06

The source is `5cb0883777e67d136f34a49ddf9641c0df5a9669` with tree
`252002d29409124d0b0aab2756d820aa04ed52c7`. The Exoboot builder is
`b594cfb14e521227debcc96c226199a3a5ab37c4` with tree
`6e26718a4635fed50cf87349ea01ca872a022d83`. Independent package
review must check the `--with-installed1280` build and its controls.

Compared with the unexecuted G05 argument plan, G06 changes the executable
to `/run/p0/p1-native14-physical-01/linux_direct16`, selects 1280 MiB and
replaces `--profile16` with `--installed1280`. The 773-byte argv, including
the final NUL, has SHA-256
`186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3`.
The original G02 CPIO, kernel, compressed read-only stock disk, no COW,
shared libraries, graphics budget, progress, wall limit and display
geometry are unchanged. G06 uses a fresh `p1-stock-gpu-g06-01/sample-g06`.
The separately controlled observation port is 26414. This launcher neither
starts a server nor sends any guest input.

## Previous attempts

The G04 closure and all six terminal files remain pinned. The exact G04
check in the G05 launcher is inherited. G05 stopped before the runner.
Its planned argument hash is checked offline. There must be no G05
`argv.nul`, runner, guest logs, capture directory, or other post-admission
artifacts, including dangling links. G05 is never retried.

The new guard checks the same boot, the G05 supervisor reservation and
absence of PID 17631. It verifies the seven seals from the 0067 closure,
the launcher digest file, the two PID files and the boot file. Admission
was 2023520 KiB. Final admission was 2023256 KiB against 2023424 KiB
required. The expected stderr line is `G05_REFUSED final_memory`.
A reused PID also blocks admission.

## Memory

The new gate is **1736 MiB, or 1777664 KiB**, measured as MemFree minus
CmaFree with zero swap. The same check applies at preflight, launch,
admission and final admission.

| Component | MiB |
| --- | ---: |
| Full installed guest mapping | 1280 |
| Disk backend | 8 |
| Greater of startup 280 and runtime 24 plus GPU shadow 256 | 280 |
| Host reserve | 128 |
| Capture | 8 |
| Evidence | 16 |
| Additional mapping and host allocation margin | 16 |

The prior 440 MiB reserve is preserved. The installed adapter maps one
1280 MiB anonymous span in three guest banks, without another staging
copy of the CPIO. At 4 KiB pages and 8-byte entries a fully populated
1280 MiB mapping accounts for 2.5 MiB of leaf page-table entries before
higher levels and allocator overhead. The extra 16 MiB is a conservative
allowance. It is not a measured high-water mark. No savings from lazy
page allocation enter this gate.

The GPU shadow allowance does not independently bound renderer allocations
or scatter-gather metadata. With 16-byte entries, 256 MiB backed in
4 KiB fragments requires 1 MiB of entries. Much smaller fragments can
raise this substantially. This launch procedure does not enable a lower
GPU quota. Earlier free-memory observations cannot admit a later attempt.

## Physical control origins

Use the `g06-native14-pins-v1` schema with the same field names as the G05
contract. Each reviewed control must match its expected label, run, exact
stdout, zero status and empty stderr. The generator compares each complete
record to the pinned G05 record of the same name. An exact match selects
the existing Native13 binary and results on the same boot. A changed
executable requires its fresh Native14 physical receipts. There is no
fallback between the two roots. A size change with an unchanged digest
or reuse of another control's digest is rejected. The generated build
contract records the origin of each control. Native14 is always required
for the actual runner.

## Reproduction

The generator expects adjacent G04 and G05 evidence directories. Set
`G06_BUSYBOX` and `G06_MUSL` to the sealed offline AMD64 BusyBox and musl.
For an isolated scratch folder set `G06_G05` to the G05 evidence directory.
The optional `G06_PROOF` points to the private G04 archive directory
`proof-20261220T034619.633214Z`.

```sh
python3 -B -m unittest -v test_launcher
python3 -B -O -m unittest -v test_launcher
python3 -B make_launcher.py --base "$G06_G05/launch_stock_gpu_g05.sh" | sha256sum
```

With neither contract argument the only output script is a refusal preview.
It exits 2 before checking device paths. It has 13302 bytes and SHA-256
`d70d8c09397c5b56306a5a35b16ae6dbe9b4e9f20bff0fba188a19caf633d465`.
One missing argument or a mismatched seal fails without script output.
After independent package and receipt verification, generate LF bytes
locally with an independently reviewed contract digest.

```sh
python3 -B make_launcher.py --base "$G06_G05/launch_stock_gpu_g05.sh" \
    --contract g06-native14-physical-pins.json \
    --contract-sha256 "${G06_CONTRACT_SHA256:?independently reviewed SHA-256 required}"
```

Tests use isolated shell functions with synthetic files and a local
BusyBox parser. The G05 supervisor stat and final meminfo are represented
by their authentic seals in the generator and synthetic bytes in the
shell tests. No supervisor, physical device, real guest or HTTP service
is used. No physical result is inferred from this procedure.
