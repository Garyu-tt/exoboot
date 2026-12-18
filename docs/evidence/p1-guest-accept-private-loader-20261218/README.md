# Private-loader acceptance helper controls

Source: Exoboot `2d8871c6ab2a62471a064a504538959ff45010a7`.
Helper SHA-256: `a3b308a7ea62bc41a45f4510197c1a68f12b14499ab4b4c8529ac1cc6f48ed3e`.

**PASS:** 40 real local process/FIFO controls with the host POSIX shell and GNU
applets, and the same 40 cases using actual BusyBox 1.38.0 `ash` and applets.
The BusyBox run used unchanged pinned Alpine BusyBox/musl executables on the
Mirbi host, not a guest or physical device. Both dynamically and statically
linked fixtures were built from the retained C source and only recorded input
bytes; no delivered command was interpreted.

The default five-argument mode accepts direct static and dynamic executables
and rejects a process explicitly launched by its loader. The opt-in private
loader mode accepts the exact loader/runtime pair and stock prompt. Changed
hashes, paths, executable mappings, argv, stdin/stdout bindings, PID file,
serial inode, finished status and invalid prompt/prefix/size are refused.
The test multiplexer schedules actual signals, file replacements and fd changes
after the child has opened its FIFO; it does not substitute identity data.

The after-open identity mutations returned writer status 76 without writing
any bytes. Ordinary kernel text appended after the observed prompt remained
acceptable. Freshness, exact observed prefix and shared once-only reservation
checks passed. The real blocked-open and blocked-write cases terminated in
about 3.2–3.3 seconds; GNU timeout returned124 and BusyBox timeout143. Both are
recorded as uncertain delivery and are not retried.

`host-validation.json` and `busybox-validation.json` contain per-case results,
timings, source hashes and fixture identities. `busybox-run.json` and its raw
stdout/stderr identify the actual BusyBox/musl files and build environment.
The source was independently reviewed by the root agent before deployment;
the review scope is recorded in `evidence.json`.

The two `.tgz` files preserve raw process snapshots, NUL-delimited argv,
selected/full mappings, delivery and identity receipts, command/captured bytes,
stdout/stderr and mutation markers. Each archive contains a manifest for all
original regular fixture files. ELF copies and the intentional over-limit UART
fixture are excluded from the archive but retain their size and hash in that
manifest. No failed source/test run was discarded: both complete qualification
runs passed on the same sealed helper and test bytes.

These controls establish the host delivery protocol, not a guest response,
interactive physical acceptance, standard guest driver, desktop or KDE result.
See `tools/p1/guest-accept-once.md` and the executable test recipe for usage and
reproduction. The physical operator must separately verify the later complete
nonce/architecture/kernel/arithmetic/prompt response.
