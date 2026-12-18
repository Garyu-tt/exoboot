# P1 standard guest Ethernet: DHCP, DNS and CPU boundaries

The original Alpine guest obtained a real DHCP lease and resolved the ordinary
repository hostname through Skrillex's standard VirtIO-net device and the
existing native host libslirp backend. The first run stopped at CLC in the
diagnostic kernel's checksum-copy routine. After that CPU instruction was
implemented, the unchanged guest passed DNS and began HTTPS, then stopped at
XORPS in its original libcrypto. The next unchanged-input run passed that
instruction and stopped at a MOVAPS register form in the same original library.
After implementing that register/packed-shift loop, the next actual stop is a
memory NOT instruction in original libcrypto. HTTPS and repository downloads are not yet
qualified through Skrillex by this packet.

An independent QEMU control completed the same guest probe through DHCP, DNS,
HTTPS repository refresh and a package download. These are separate results.
No physical device, host radio configuration, stock-kernel acceptance or KDE
acceptance is claimed here.

## Exact inputs

| Input | SHA-256 |
| --- | --- |
| Skrillex source commit | `94b39f59bd2e4036a76dbc427a3aa8ed890d46a5` |
| Skrillex source tree | `e9c04df9dfb7a239ef56580edc6b674f3226c359` |
| Hosted `ld16-reference-net-user`, 301368 bytes | `134448776569ffbd3bc6a98ccd12952dd062b5d96f7d5799b2d6df9e5018d039` |
| Diagnostic Linux 6.12.117 kernel | `de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59` |
| Original Alpine 3.25.1 minirootfs archive | `b1382140c8e6c1b83d2aa7a1e2f1ea96d049110e9e75f79ea64af63ec0fa5a53` |
| Probe image06, 3834353 bytes | `0ca2d2b3cacf835c2667a42e10982c7c47c0c91abd962294648e4513df60c169` |
| Original host libslirp 4.8.0, 149336 bytes | `12ee83fb069a5be30b9e450f69a5e07eec4861f2e9b574c46a4052f086c341f3` |

The image preserves all 520 original distribution members. Only the diagnostic
init and `/p1/network-test.sh` drive the standard tools. The original DHCP hook,
BusyBox, musl, APK, CA bundle, package keys and repository configuration are
unchanged. The nonce is `052a81192a30cbed09a439a9ffb2c2a1`.

The optional adapter records MMIO `0xf0002000`, PIC IRQ 7, MAC
`02:53:4b:52:00:02`, and its host dependency. It uses no physical network driver
or custom TCP/IP implementation. The runtime's explicit `--rtc-host` option
records the selected native UTC in its diagnostic log; the guest reads the
ordinary CMOS clock. No TLS or package trust option was disabled.

## Observed Skrillex run

`dhcp-clc-stop/reference-94b39f5-network-01` contains the exact started/result
receipts, serial bytes and runner log. The fresh software run started at
2026-12-18 05:07:24 UTC and ended after 286.113815 seconds with exit code 3.
Its 900-second wall bound was not reached. No guest input commands were sent.

The standard guest driver discovered the virtual device. Original `udhcpc`
completed DISCOVER/SELECT and received a lease for `10.0.2.15/24`. The unchanged
distribution hook installed the route through `10.0.2.2` and resolver
`10.0.2.3`. The ordered DHCP marker appears after the actual address, route and
resolver output. The host adapter recorded five transmitted frames, two
received frames and zero guest errors or dropped frames.

The next original program was `nslookup cdn.alpinelinux.org`. The CPU stopped at
`ffffffff812dd1d8`, `csum_partial_copy_generic+0xc8`, with bytes
`f8 0f 1f 80 00 00 00 00 48 8b 1f 48 11 d8 ff`. The first byte is CLC.
The exact diagnostic kernel `vmlinux` and disassembly are pinned in
`clc-attribution.json`; no instruction or guest code was patched.

The final runner records 317689384 retired instructions, 74590 calls,
RFLAGS `0x202` and defined-flags mask `0x5b`. Complete general registers, XMM
state and 64-byte RSI/RDI reads are preserved. The RDI bytes include the DNS
question under construction. A translator regression and unchanged-input
replay are the next gate.

Serial: 7854 bytes, SHA-256
`63cb3a4a63f10303b16fdb3b756496f4065a9a8532018754e2a8a3049ddb21a9`.
Runner: 6877 bytes, SHA-256
`18a56c0514df55ea53e41a7f73a669833eec50bf9aa8550759aeab4290915ee1`.

## CLC fixed: real DNS, then original libcrypto XORPS

`dns-xorps-stop` preserves the second run, exact build receipt and launcher.
Source commit `ee954faa75418543056268a9debdb43590264eb3` is the network
runtime plus the CPU agent's CLC fix, without changing guest inputs. Its tree is
`05a6bbf080375b4f85001a6c42fe2d4d8d3f5d25`; the 301368-byte executable has
SHA-256 `f582a873b5f345a8a6bc05dd2bdbdb0948f669d5f89c4dac022aa9afcc7766db`.
It started at 2026-12-18 05:21:27 UTC and stopped after 366.140236 seconds with
exit code 3, before the 900-second bound. No guest input was sent.

The unchanged tools completed DHCP and resolved `cdn.alpinelinux.org` through
the configured `10.0.2.3` resolver, printing both IPv4 and IPv6 records. The
ordered `P1NET-DNS` marker precedes APK's actual HTTPS fetch attempt. This does
not establish usable IPv6 connectivity: this adapter provides IPv4 NAT and
the DNS answer may contain records for both address families.

The CPU stopped at `00007fc82c50b16f` after 364935349 retired instructions and
82939 calls. Captured bytes `0f 57 c0` are `xorps %xmm0,%xmm0`. They match a
unique 14-byte sequence at file offset and ELF virtual address `0x31216f` in
the original `/usr/lib/libcrypto.so.3`, 4997904 bytes, SHA-256
`562391bace1db9f892b4c99fbba2d682b0035eb0374fe7e90e073c7189297c19`.
The resulting inferred load base is `0x7fc82c1f9000`. Program headers and
adjacent disassembly are included; no exact function name is inferred from
the stripped ELF's nearest exported symbol. The full actual general registers,
XMM state, flags and memory reads remain in the runner log.

The host recorded 17 transmitted frames, nine received frames, no drops and
no guest errors. These counters and DNS output are network progress, not an
HTTPS or package-installation success marker. The exact guest ELF and TLS
settings remain unchanged for the next translator fix.

Serial: 8843 bytes, SHA-256
`f266be5a2cf09b9dd0dc6bfa9b1452f0c463d3ba99091ffed024416cd95496b4`.
Runner: 7658 bytes, SHA-256
`47d370771bd7cade30400a6163ee6cad361648d1307ab8f68a13a171ae0bbec6`.

## XORPS fixed: next original MOVAPS register boundary

`movaps-register-stop` preserves the third actual network execution, with the
CPU agent's XORPS fix integrated as source
`0dbfcf2f0c9475414dfc48cfeec2b74e3ca37b65`, tree
`b3ef23239a077be05d33d4e5aaab23616cac87ac`. The 301384-byte hosted executable
has SHA-256 `0960475dc2f6e5af0d0d8f3cb5e671ba02228835f2d6d3bcf2eaff1404b4dca4`.
The original kernel, image06, nonce, repository settings and trust verification
remain unchanged. The run started at 2026-12-18 05:47:24 UTC and ended after
410.158869 seconds, exit 3, before its 900-second wall bound.

DHCP and DNS complete again. APK begins its ordinary HTTPS fetch, then the CPU
stops at `0x7f572d105eee` after 414068191 retired instructions and 89561 calls.
Bytes `0f 28 d8` encode `movaps xmm3,xmm0`. The complete 14-byte witness occurs
once in the original libcrypto above, at file offset and ELF address `0x9ceee`.
The inferred runtime base is `0x7f572d069000`; no function name is inferred from
the stripped symbol table. Complete registers, XMM state and flags are in the
raw runner. Adjacent ORPS bytes in the saved disassembly are static inspection,
not evidence that execution reached another unsupported instruction.

The adapter records 18 transmitted frames and 10 received frames, with zero
drops and guest errors. HTTPS completion, repository refresh and package fetch
remain unconfirmed through Skrillex. The original guest library was not changed.

The first launch attempt named `network-03` had a stale predecessor tree in its
strict identity assertion and was rejected before creating the run directory
or executing the guest. Its exact script and traceback are retained. The corrected
`network-04` uses a new output directory; it is the only actual run of this CPU
candidate, not a duplicate replay.

Serial: 8843 bytes, SHA-256
`9df119063d4bb2abc4e0fd141bdc81a4f76c3fce4e1edb17d5adfc4f3fd0e556`.
Runner: 8250 bytes, SHA-256
`51b22f83828eb6401ddb698fc8d6453ac5ee1c105da1108f75cf3bd8b315c1af`.

## MOVAPS loop fixed: original memory NOT boundary

`not-memory-stop` preserves the next unchanged-input run, integrating the CPU
agent's source `fe7b17784ab7b5a730230a6062f3c696c8a9fd31` as network runtime
`4466f281a25d554a53d3c187ac4c45a4cb357edd`, tree
`02e95d60b9b6f7a55120380b8651198b8d9ba94b`. The exact 301376-byte binary has
SHA-256 `0166534eb4469536dfc1cff33e9ea87100193bd46baeb3617e6dd2eb2b7f5456`.
It started at 2026-12-18 06:07:04 UTC and ended after 411.167564 seconds with
exit 3. DHCP and DNS passed; APK's HTTPS request remained incomplete.

At `0x7f1a3591ccdd`, bytes `48 f7 57 a4` encode a 64-bit NOT of memory at
`RDI-0x5c`. The actual RDI is `0x7f1a353b0844`, so the effective address is
`0x7f1a353b07e8`. This address precedes the captured forward RDI memory read;
its operand bytes were not captured. The zero-filled forward region must not
be substituted for the unknown operand in a regression.

The captured 14-byte sequence has four occurrences in the same pinned original
libcrypto. Only ELF/file address `0x26dcdd` yields a page-aligned load base,
`0x7f1a356af000`, from the observed RIP. The packet records all four candidates,
the alignment calculation and adjacent disassembly. This is a qualified
alignment inference, not a unique-byte match or a claimed exact function name.

The stop occurs at 416268834 retired instructions and 89878 calls, with RFLAGS
`0x202` and defined-flags mask `0x7f`. Full actual GP/XMM state and the available
memory reads are retained. The host counted 18 transmitted frames and 10
received frames, with no drops or guest errors. Guest files, keys, certificate
verification, kernel, image and nonce remain unchanged.

Serial: 8843 bytes, SHA-256
`aac42dc4c06129cbdede88b0762f9c7a842ce1c2f1b9120e945197e2ca8729c8`.
Runner: 8380 bytes, SHA-256
`7dd7d14b7650d29883959a310059c833b92db57c301ee55c95da84ae40e4c8d8`.

## Independent QEMU control

`build-qemu/qemu-network-01` uses the original QEMU TCG executable and standard
VirtIO-MMIO network device. It completed every marker and the original dynamic
shell prompt in 15.040022 seconds. The supervisor then terminated only its
owned process; QEMU returned zero. That zero is not a guest shutdown or a
Skrillex result.

The guest resolved `cdn.alpinelinux.org`, refreshed the ordinary main/community
repositories with stock APK defaults, and reported 28647 available packages.
It downloaded `ca-certificates-20261020-r0.apk` into guest RAM, SHA-256
`5702c1776910ecdb12917c0d5f77427714ee52e7cea10a1c9471ba334958ad03`.
It did not install or substitute a package. Raw QEMU serial is 10492 bytes,
SHA-256 `e3231188335f2899a12c968f924835cae3b8aa50b9b56bc61fb6d988f9fa0903`.

The host build packet also preserves the initial launcher error (no `make` on
PATH, before compilation), its correction to the already installed pinned
`make`, exact clean source checks, successful adapter/default-CLI tests, and
all four resulting executable hashes. No dependency was rebuilt to bypass a
guest or translation failure.

## Reproduction and retained artifacts

Use the pinned rootfs, accepted S27 rescue binary and
`tools/p1/make-alpine-rootfs.py --network-probe-nonce
052a81192a30cbed09a439a9ffb2c2a1` in a fresh output directory. The precise build
command, manifest and original recipe bytes are in `build-qemu`. Use the saved
launchers with fresh output directories and exact source/input checks. The
Skrillex adapter documentation is `docs/host-user-network.md` in its repository.

Remote image and packets remain at
`/srv/mirbi/memory/projects/p1-a6a743/alpine-rootfs-06-network`.
The original disk fixture, prior accepted images and active stock Ubuntu cold
run were not modified.

| Archive | Bytes | SHA-256 |
| --- | ---: | --- |
| `network-build-qemu-evidence.tgz` | 22756 | `af5d3e1745e103252ca6e4a1473de616480b884eb619c99bb6970faee8698bc1` |
| `reference-dhcp-clc-stop.tgz` | 14258 | `eb301d54ca44c36381164a65cb50c9a6ae7144fc59e974cc19f762316bbd1477` |
| `reference-dns-xorps-stop.tgz` | 12210 | `6f6584e635d19a8a68db5d457998409d8b6ada0940594441df964b020350f616` |
| `network-movaps-register-evidence.tgz` | 13408 | `579995ca64f10bc2843769f992d3dac1e48a0815da85ca6ae544e527dab55c21` |
| `network-not-memory-evidence.tgz` | 13165 | `1a53ab5c7c0e6d592e2ae5e9c5bad38977bf78c085077e055414c1b0a0f42155` |

The original Ubuntu kernel cold-boot gate is independent. The custom
kernel here only localizes the translation and virtual-network behavior.
