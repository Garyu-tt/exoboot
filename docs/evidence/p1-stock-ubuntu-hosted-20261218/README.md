# First full stock Ubuntu hosted run: preparation and running prefix

The first Skrillex run with the prepared **complete Ubuntu/Plasma disk**, the
original distribution kernel and its normal generated initrd started once at
**2026-12-18 08:34:06 UTC**. This packet freezes its input validation, three
small prerequisite controls and an early running prefix. It does **not** claim
that this run has reached systemd, a desktop or physical GPU acceptance. A final
result belongs in a later packet; the captured prefix is not a completion log.

The earlier full desktop control used QEMU and llvmpipe. This is the first
attempt to boot that same complete stock image through Skrillex. The previous
Skrillex stock-kernel run used a diagnostic initrd and is a separate result.

## Exact candidate and inputs

| Item | Identity |
|---|---|
| Skrillex commit | `082cee6e39620f35600506287057b1b79be8e5d4` |
| Whole source tree | `364f953f1d0b2be7875b9ca1e2e1fd062a3ffb3c` |
| Hosted executable | 356,824 bytes; SHA256 `0e156054a126b72f4a3bd0347dc7b18b7d73020b6273749512def3401a234948` |
| Original Ubuntu kernel | 15,128,968 bytes; SHA256 `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Normal generated initrd | 19,657,493 bytes; SHA256 `6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863` |
| Original ext4 disk and initial mutable copy | 3,221,225,472 bytes each; SHA256 `32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202` |
| Approved run plan | SHA256 `0c210a2d64ce89b8cb7ef12e580dbe4151c05d29f3636795a90d86bdafe4bdca` |
| Supervisor script | SHA256 `df80c0ad80ef1284504a3977ab3e69c40a0cbd4af7d3395b4ca0e726deb7a64b` |
| Runtime transport archive | 500,908 bytes; SHA256 `7be221142a456ffbe05e0098121d03f07f0bcc7c58fbee4a80c4baa3dd45b1b7` |

The build reused private upstream VirGL 1.3.0, libslirp 4.8.0 and native Zstd
1.5.7. `preparation/runtime/evidence/` contains the actual GCC 14.2 build recipe,
flags and output. The source checkout was clean. No guest binary, guest source,
CPUID capability or package was changed for this attempt. The candidate includes
the already qualified host RNG-seed setup record; its random value is not logged.

The original VM disk remains at:

```
/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-session-disk-01/ubuntu-desktop.ext4
```

The isolated run directory is:

```
/srv/mirbi/memory/projects/p1-a6a743/stock-desktop-hosted-01
```

Only its `inputs/ubuntu-desktop.ext4` is attached read/write. The preparation
opened and locked the original, copied to a new partial file, checked the whole
source and destination SHA256 plus source device/inode/timestamps before and
after, verified distinct inodes, then renamed the verified copy. Kernel and
initrd were separately copied and verified. No image was mounted by preparation.
The original identity and all 53 pinned input/dependency files were checked again
by `--validate-only` and by the actual supervisor before starting the guest.

## Observed small controls

| Control | Actual result and scope |
|---|---|
| Host EGL/VirGL adapter | Exit 0. Actual Mesa llvmpipe LLVM 19.1.7, OpenGL 4.5, Mesa 25.0.7. Eight commands, five fences and 49,152 copied bytes; MMIO rollback, texture transfer/readback and live-context cleanup. Software host control only. |
| Combined translated MMIO plus seed | Corrected fixture exit 3 at intentional HLT after 16 instructions. Output bytes `02 01 10 09 20`: block/net/GPU IDs and setup record type 9, size 32. No seed bytes and no whole Linux boot. |
| Original kernel/initrd startup | Exit 3 at the explicit one-instruction limit, RIP `0x1000093`. The native Zstd loader verified all four ELF segments and ELF SHA256 `f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390`. Original kernel entry `0x1000090`; all requested backends initialized. |
| Full plan validation | Exit 0 in 34.426 seconds; all pinned hashes and original identity valid, 11,130,785,792 bytes available host memory. `run-01` did not exist at validation. |

The first synthetic combined fixture was incorrectly paired with the profile16
boot page tables: it accessed the MMIO hole before setting up guest mappings and
faulted after two instructions at `0x100020a`. Its failed result, trace and raw
logs are preserved. The same fixture bytes then passed in the existing flat
32 MiB fixture layout. The real original-kernel test and full run retain
profile16. This corrected the test setup; no production translator or guest
image change was made to hide a fault.

## Approved full-run scope and limits

`preparation/run-plan.json` contains the exact absolute argv, selected environment
and dependency closure. The guest uses 1,536 MiB RAM, a finite 8,000,000,000
instruction budget and 1,100,000 call budget. The outer guest timeout sends TERM
at 7,200 seconds and KILL after a further five seconds. The supervisor also has
its own monotonic wall check and a log-size bound. It records process IDs and
Linux process start times before targeting only its owned process group.

The original kernel is entered through the optional standard native-Zstd ELF
loader. It uses the normal initrd and `root=UUID=8f40a6a7-43c6-40df-8fe1-000000000002`
with `systemd.unit=graphical.target`. The guest command line does not override
init with the old diagnostic shell. It requests the existing serial console,
one CPU and the supported legacy interrupt/timer platform. The standard VirtIO
block, network and GPU devices use their existing separate MMIO/IRQ assignments.

The host renderer is explicitly **software llvmpipe**. No presenter is attached,
so **zero connected scanouts** are advertised. This attempt can establish stock
rootfs, systemd and original-driver behavior, but cannot establish a visible
KWin desktop or hardware acceleration. A real frame-receiving presenter will
be a separate opt-in host control; this running candidate is unchanged.

No guest input is injected. If both systemd PID1 output and the image's original
serial root prompt appear, the supervisor retains another 30 seconds then stops
the owned process group. Otherwise it preserves the first actual fault/stop or
finite budget result. It checks original disk identity/SHA after completion and
records the mutable output disk SHA. Core dumps and sensitive guest register,
operand and RCX-tail diagnostics are suppressed while host RNG seed is enabled;
RIP/opcode/progress logs remain available.

The approved invocation, already launched once, was:

```sh
python3 /srv/mirbi/memory/projects/p1-a6a743/stock-desktop-hosted-01/run_stock_desktop.py \
  --approved-plan-sha256 0c210a2d64ce89b8cb7ef12e580dbe4151c05d29f3636795a90d86bdafe4bdca
```

Do not rerun it against an existing `run-01` or changed mutable disk. A future
attempt needs a fresh directory/copy and a newly checked plan. This packet is a
recipe and provenance record, not permission to repeat an active test.

## Preserved packet

- `preparation/`: all 65 selected preparation files, including failed fixture
  evidence, corrected controls, exact build/plan/supervisor and byte hashes.
- `preparation-export-01.tgz`: 37,520 bytes; SHA256
  `35cd9b9be233671b6c101bace208e5fe2f74d3fb659ead6340a3f4dcef96ab01`.
- `first-run-prefix-01/`: immutable early log prefixes, executable argv/maps,
  process identity and capture metadata. The guest is still running at capture.
- `first-run-prefix-01.tgz`: 5,242 bytes; SHA256
  `2dcc4c30d5b54ecb88f0beafe6a419e4033d44e5b98a62d2265ff86997f233f3`.

The supervisor PID was 484581 (start time 177667344), timeout PID 484802
(177670690), and runner PID 484803 (177670691). These are historical identities,
not reusable process-control targets. The disk, kernel/initrd and dependency
binaries remain at the pinned VM/local locations and are not committed here.
No COM3, SD, boot-slot, physical host or Wi-Fi action was performed in this lane.
