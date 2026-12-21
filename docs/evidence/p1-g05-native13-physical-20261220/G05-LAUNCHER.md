# Offline G05 launcher verification

This candidate keeps the 1536 MiB guest and the 1976 MiB host admission test.
With zero swap, MemFree minus CmaFree must reach 2023424 KiB at preflight,
launch, admission and final admission. The 0058 observation before staging
left 4564 KiB. It establishes no permission to run after staging.

The only change in argv is the Native13 executable path. The guest still
uses the G02 initramfs, original kernel, compressed read-only stock disk,
unchanged host libraries, the original 720x1280:90 output setting and the
graphics budget of 12000000000 retired instructions and 1650000 calls.
Progress reports cover 8000000 instructions. The wall limit is 24000 seconds.
No HTTP service is configured here. Port 26413 belongs to a separate G05
observation procedure.

The generator checks the original G04 launcher and argv, Native12 pins and
G04 closure by SHA-256. The generated shell checks the G04 terminal files,
the prior launcher, argv, runner-start.stat, recorded boot, start and end,
retired process identities and the absence of another runner. A reused PID
also blocks admission. The recorded launcher PID is expected to equal the
G04 supervisor PID, as in the previous launch procedure. The local G04
snapshot independently establishes the runner's parent, not the contents
of launcher-pid. The live check is mandatory.

## Local tests

Use pinned AMD64 BusyBox and musl from the offline fixture. Set G05_G04
to the directory containing the original G04 launcher, G04 closure and
Native12 pins if the two evidence directories are not siblings. Set
G05_PROOF to the private proof-20261220T034619.633214Z directory for the
additional archive test. All shell calls use parser checks or isolated
functions. The suite never runs a supervisor or guest.

```sh
python3 -B -m unittest -v test_launcher
python3 -B -O -m unittest -v test_launcher
```

From the workspace scratch directory the following environment works.

```sh
export TMPDIR="$PWD"
export G05_BUSYBOX="$(realpath ../../collector/offline/busybox)"
export G05_MUSL="$(realpath ../../collector/offline/ld-musl-x86_64.so.1)"
export G05_G04="$(realpath ../../exoboot/docs/evidence/p1-g04-native12-physical-20261220)"
export G05_PROOF="$(realpath ../../display/g04-observe/observation-loop-01/proof-20261220T034619.633214Z)"
```

## Generation

Without a contract, stdout contains a refusal preview that exits 2 before
checking device paths. Supplying only one contract option fails without
writing script bytes. In a sibling evidence directory the default base path
resolves automatically. In scratch, pass the base explicitly.

```sh
python3 -B make_launcher.py --base "$G05_G04/launch_stock_gpu_g04.sh" | sha256sum
```

The preview has 11206 bytes and SHA-256
`f5208ede4d91fff275d7902b3a1bc281cebdd4e5aff65ad55023ceb86943af15`.
The actual script hash depends on the independently verified physical
contract. A complete contract requires the reviewed source, tree and
builder, unchanged host libraries, a new runtime and successful results
for all three controls. Each includes the exact executable seal and
stdout, status 0 and empty stderr. The half-store stdout has 91 bytes and
SHA-256 `98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0`.
The 769-byte argv digest is
`ec91876e23a370b66005be5fea7220d4fe96453581faf50b279c12d752653f20`.

After separate package review and physical control verification, use the
independently accepted digest of the complete contract. This command only
prints the generated LF bytes. It never deploys or starts them.

```sh
python3 -B make_launcher.py --base "$G05_G04/launch_stock_gpu_g04.sh" \
    --contract g05-native13-physical-pins.json \
    --contract-sha256 "${G05_CONTRACT_SHA256:?independently reviewed SHA-256 required}"
```

Shell checks still require the real control binaries and their device-side
receipts, successful admission, and a fresh sample directory. Local tests
alone cannot verify physical success or guarantee memory headroom.
