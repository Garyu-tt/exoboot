# G11 driver, Xorg help and setup on Switch Lite

The guest bound VirtIO GPU, exposed card0 and renderD128 and reported a
1280 by 720 mode with VirGL advertised. The first retained prompt followed
the driver pass. The original ext4 guest volume was read-only. The readiness
check validated six device entries, six original files and an exit status
of zero from Xorg help. Its standard output was empty. Standard error had
6,666 bytes with SHA-256
`0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.

These are distinct checkpoints of the original [G11 run](../README.md).
The WSL connection was interrupted twice during the run. The same console
boot, runner start record, supervisor and argument vector were rechecked
after recovery. Observer times bound individual observations. They neither
date the guest events precisely nor establish continuous coverage.

| Checkpoint, 21 Dec 2026 UTC | Instructions | Calls | Serial bytes | Snapshot SHA-256 |
| --- | ---: | ---: | ---: | --- |
| Driver and prompt 08:13:49.430945 | 3,769,859,051 | 490,972 | 54,422 | `d8fb772f0b1b313d74daf8b214fbd97bb0378ff28be310e663d24208cca87e58` |
| Readiness complete 09:59:50.823592 | 7,147,544,041 | 939,887 | 66,514 | `65ac42e365ba2c1ae7796d3732e3b1cf8b2cc79918ae3e507c7714a8ba733f8e` |
| Setup seal 10:06:13.428889 | 7,339,628,114 | 965,221 | 67,385 | `0e830e4f6a09671632b57dd686fbdc3b9a8ee512eb4069f1c3c930147e43b323` |
| Pre-launch recheck 10:12:32.293153 | 7,539,703,889 | 992,930 | 67,385 | `ece8facd6b177b280b0e805d70ca4a1a5e71d7b3ff1148bd165b6bdfd543769c` |
| Six manifest lines 10:19:19.736043 | 7,747,800,843 | 1,019,974 | 68,222 | `b0107277ef5981581053923e9bf044e707c2e7b3d327cc559695b3236e43c23f` |

All five samples share binding SHA-256
`203cd8a82bc4cf56bf3e9a811d9494d15a8d1743fd1e737c257219bf2d4dbacd`. The last
sample has 968 checked runtime pairs. The retained original manifest
configuration has SHA-256
`2b42a3f4c1103debd004f40f3f91c61ffe18eb2a30475ea99b4d1064696e019e`.
Only the pre-launch setup, six manifest responses and earlier stages
are qualified here. A later guest response must establish dispatch and
a separate status response must establish readiness. These checks do
not establish application pixels, physical visibility or accelerated 3D.

## Why the first host check refused delivery

The 799-byte setup line (including LF) was echoed across ten CR CR LF
continuations. The prompt left 60 columns on its first line. Nine further
lines had 80 characters each. The last 18 characters of the assignment
appeared as `G11_XORG_""SEALED)` on wire line 1131. The real response was
`G11_XORG_SEALED` on line 1132. A prefix matcher treated both as protocol
lines. The host refused before reserving or writing the Xorg start payload.
The serial length and digest were unchanged, the start delivery record was
absent and only two earlier delivery records were present.

The retained diagnostic host controls have a separate, narrowly scoped
revision. Each requires the complete setup prefix digest, exact line number,
state and bytes. The sender also uses its new private RAM directory.
The original prompt, live owner, binding, single-use, payload and capture
checks stay in effect. The next independent ownership check preceded the
first delivery of the Xorg start payload, recorded at 10:15:20 UTC. The
six manifest responses above followed this delivery. No prior guest input
was repeated.

[check_host_delta.py](check_host_delta.py) compares both archived sets
as inert files against six hashes and the exact permitted changes. It
creates no operational scripts. The original BusyBox predicate refused
the retained setup prefix. The revised predicate accepted it and rejected
a damaged echo, an altered response and a second real marker. The sender
and both capture predicates were also checked on synthetic transcripts.

## Offline reader

[derive_echo_reader.py](derive_echo_reader.py) freezes a second local reader
from the original populated source contract. Only the collector and its
seal in the reader change. The closure module stays
byte-identical. The original reader, snapshot files and checkpoint pins
remain in their original locations. The reader checks the first 67,385
bytes, readiness response, prompt, continuation structure, original
799-byte payload digest, real response and next prompt before excluding
the echo tail from one uniqueness test. All other checks still see every
byte. The verified physical setup prefix passed and three separate
mutations failed. Synthetic tests bind their own synthetic prefix inside
the test process only.

| Part | SHA-256 |
| --- | --- |
| Setup prefix | `1c58dc2912bd9c5a850cecb7ddb5dffb65317e973f72d8c52c8c9fac256be7f7` |
| Setup payload | `7d066f5f6188f7a8967e7481e4b7a4eafea8ba15130a2ab77a393f19fe3406da` |
| Original source contract | `d3ed4ccbb4e634deec1123a32f4b0c826b0579d932579c0845fcb8f69957bbbd` |
| Derived source contract | `78a546006833fe8f1e1b9436541bf025b1b7c0c10abeef363fddb23013751f29` |
| Derived collector | `3955fd825a6850ad5950b349fe21854afbf14b844ca7517e914fe9f4319a6af9` |
| Derived reader | `4f7aff2d9777b7ca3c8bcbc0edff2416da757a061ef948ffecb0afc5ccf947f3` |
| Derivation receipt | `5c17acb4a3e1b5cbc753fc06ea2e0532fba4acde1b65ff992cb24cca6343f33a` |

From this directory, set EXOBOOT_ROOT to the complete checkout. The first
command runs with synthetic observations only. The 40 Windows cases with the original literal and six Linux cases with
a synthetic input passed. The optional literal source
is the approved private sender read as data. The remaining commands need
the original private contract with its independently retained digest and
the two retained sets of controls. Choose an unused destination.

```sh
python3 -IB test_echo_reader.py --release .. --exoboot-root "$EXOBOOT_ROOT"
python3 -IB test_echo_reader.py --release .. --exoboot-root "$EXOBOOT_ROOT" --literal-source "$BEFORE/g11-send-once.sh"
python3 -IB check_host_delta.py "$BEFORE" "$AFTER"
python3 -IB derive_echo_reader.py --release .. --contract "$ORIGINAL" --contract-sha256 "$DIGEST" --output "$NEW"
```

Use the same derived modules throughout client interval verification,
collection and closure. Preserve the original manifest checkpoint and
the separate source contract for downstream geometry checks. No serial
contents, authentication files, live scripts or frame data are included.
