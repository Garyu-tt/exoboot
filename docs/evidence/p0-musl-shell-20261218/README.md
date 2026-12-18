# Reproducible alternative musl shell input

This evidence set preserves the separately built musl 1.2.5 / BusyBox 1.37.0
guest input. It does not record a physical Switch result. The exact unchanged
`/init` and image generator are inherited from the earlier shell image; only
the `bin/busybox` cpio payload changed, as independently checked in
[musl-image-independent-review.json](musl-image-independent-review.json).

The saved image is [initramfs-musl95a3.cpio.gz](initramfs-musl95a3.cpio.gz),
118,215 bytes, SHA256 `76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08`.
Its static x86-64 BusyBox is 214,824 bytes, SHA256
`993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333`.
The fresh independent build reproduced both byte for byte in 52.159 seconds;
all nine build/validation steps returned zero. Seven output/configuration/library
identities match the original build. This is a build result, separately qualified
from both hosted guest command execution and physical acceptance.

Use the exact [recipe](../../../tools/p0/build-minimal-musl-shell.py) and
[author's reproduction guide](MUSL_REPRODUCTION.md), with existing pinned input
archives and a fresh output directory. No system installation is needed. The
recipe fixes compiler flags, source epoch, locale, configuration, tool hashes
and expected outputs. Disabling GCC automatic vectorization does not establish
that every generated instruction is scalar.

The complete 23-file [build archive](musl-repro-evidence.tgz) preserves every
step log, including the large musl build log. [archive-index.json](archive-index.json)
verifies all regular members against the author's extracted copy and its 22-entry
inner hash manifest. Selected small records are copied under `receipts/`; the
guide's `musl-repro-evidence/` extracted path describes the original author
workspace, while this Git evidence keeps the complete logs inside the archive.
The [independent review](musl-reproduction-independent-review.json) confirms
fresh-source reproduction, unchanged original inputs and source archive files.
Original exploratory configuration/header/applet-list failures remain recorded
in the separate image review and were not relabeled as successful builds.

The [hosted alternative reference](../p0-reference-linux-20261218/README.md#alternative-musl-input--hosted-only)
reuses approved runtime source `19f53a8`; it observed `/init`, an interactive
nonce challenge, `uname -m` = `x86_64`, the expected kernel release and arithmetic
346. Its initial no-input plan and later authorized single write are explicitly
qualified. Those hosted results do not establish Switch or display acceptance.
Candidate source `796464f` remains a separate original-input diagnostic, with a
page fault and no corresponding physical test in this checkpoint.
