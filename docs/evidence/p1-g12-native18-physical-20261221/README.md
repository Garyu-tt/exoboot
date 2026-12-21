# Native18 G12 on the physical Switch Lite

G12 started on 21 December 2026 at 12:53:46 UTC. The early observations
verify a boot in progress. The original guest driver, Xorg, window pixels,
handheld orientation and 3D have separate acceptance checks.

## Why this run

[G11](../p1-g11-native18-physical-20261221/G11-CLOSED-1239.md) stopped at
the instruction ceiling before another primary frame appeared. G12 keeps
the same Native18 executable, guest kernel, diagnostic archive, read-only
compressed volume and 779 command bytes. The presentation mode remains
`720x1280:0:wide-y` with a 1280 by 720 guest. The limits remain
12 billion instructions, 1,650,000 calls and 24,000 wall seconds.
[The historical comparison](https://github.com/Garyu-tt/skrillex/tree/641471e010fe0cec76ba336bf00b7dd5d7d017ef/docs/evidence/p1-g12-cadence-20261221)
identifies the early observations where waiting had the greatest effect
on the remaining allowance. Timings do not establish which delays are
recoverable.

The RAM diagnostic has a new run token and a small shell quoting change.
The last echo line observed in G11 could start with the response prefix.
Splitting the literal between the first and second character keeps all
798 possible nonempty suffixes clear of that prefix. The response itself
remains mandatory. The added regression tests the actual previous wrap
pattern with the sender, capture predicate and offline reader, including
a missing response and duplicate responses. No exception for the G11
transcript carries over. No changes were made to Ubuntu.

## Physical admission and observation

The [launcher](launch_stock_gpu_g12.sh) retains all prior predecessor checks.
For G11 it additionally verifies 17 sealed files, the initial process
record including its parent, and the absence of runner, parent and memory
sampler. The [observer](observer/) checked the archived predecessor before
startup. The [boundary](boundary.json) links the chain and the final G11
snapshot. Physical checks found one guarded serial receiver. The three
RAM controls were checked against fresh local files. They are private.

| Admission, KiB outside CMA | Available | Required | Margin |
| --- | ---: | ---: | ---: |
| After launcher staging | 1,925,448 | 1,777,664 | 147,784 |
| Launch | 1,925,324 | 1,777,664 | 147,660 |
| Final before runner | 1,925,588 | 1,777,664 | 147,924 |

The supervisor was 3725, the runner 5506 with start tick 31044178 and
the memory sampler 5513. The live process arguments matched the retained
bytes. Two local replays of different observations confirmed the profile,
accounting and identity. The serial prefix remained 8,696 bytes between
these readings.

| UTC | Complete samples | Instructions | Calls | Snapshot SHA-256 |
| --- | ---: | ---: | ---: | --- |
| 12:55:45 | 21 | 168,077,567 | 20,522 | `f411e6517d840c6c100cb20375250890b9c6e80ae2da02471634337187f1a263` |
| 12:56:54 | 27 | 216,099,071 | 26,384 | `a5d4ec8889075d5e1f5c2182d20d244b880849981048664d0f439193722c719c` |

| Item | SHA-256 |
| --- | --- |
| Native18 | `9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015` |
| Launcher | `c465790de6347d8d4d22707ed6e6f394c0df966af1d3aa9f2d6ef433d2fb78e8` |
| Command bytes | `e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264` |
| Runner start record | `6827ca8f645a9b4991c45539518efc89a292b8f3abb25348647d70d62330813c` |
| Previous terminal report | `47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb` |
| Boundary | `de94b1418773c68b05ce913cef20229ba86e6facdba50323c33ddd5796f037be` |
| Release list | `5c7bc0ea8a735f91614f2d4a86accac66676cd5e518768611e934b1793c2006e` |
| Observer | `54470605a920db9ccae2ab7c3d94811df1c7a685a3dace3ae5363a3a24f74416` |
| Bound reader source list | `5e3613192887d00e83450530c90afc19f798fee36a3b35356ab66c821ac5afe9` |
| Local reader pins | `77a6758be5974a2a251d7dfbeab70f861c021dfbf2dcc37f2ab20dcdd83aeb18` |

## Reproduce the offline tests

Use a separate Linux test directory. Set `EXOBOOT_ROOT` to this checkout
and `G12_CPIO`, `G12_MUSL`, `G12_BUSYBOX`, `G12_XFONT` and `G12_READER` to
the verified diagnostic archive, guest loader, guest BusyBox, original
font library and S34 HTTP reader. Use absolute paths. For the archived
regressions point `G01_SAMPLE` and `G02_SAMPLE` at verified sample
directories and `G03_HELP_PREFIX` at the archived serial prefix ending
after the help probe. Omit `--with-archives` to skip these three cases.

```sh
sha256sum -c release.sha256
(cd observer && sha256sum -c SHA256SUMS)
evidence="$EXOBOOT_ROOT/docs/evidence"
scratch=$(mktemp -d)
python3 -B test_g12_suite.py --with-archives
python3 -B exercise_g12_reader.py --controls . --evidence "$evidence" --workdir "$scratch" --with-coordinates
python3 -B exercise_g12_closed.py --source . --evidence "$evidence" --fixtures . --workdir "$scratch"
(cd coordinates && python3 -B -m unittest -q test_marker test_readback)
```

All 82 control, 46 reader, 32 closure and 20 coordinate tests passed in
ordinary and optimized Python. The preliminary packages were rejected
for stale phase and payload hashes. Both were updated from their new
sources and checked by the full suite. The 47-file list covers the final
version. Earlier G10 references in the coordinate notes describe the
origin of the method. The actual lower bound in the frozen code is G11
closure at 12:39:14 UTC. Use the actual G12 contract and review seals.
The launch, input and capture actions are single use.
