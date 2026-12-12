# R68n50 - identity-checked storage chain

Parent bda22a7c. Add optional synchronous identity verification
to the shared storage arbiter before claim, begin, end, drain
and release. SD identity binding installs this callback; ordinary
arbiter APIs now enforce it too. Block attach and filesystem
session held checks also verify. Provider must not reenter or
move/copy a bound object. Failure latches FAULT and preserves
outstanding I/O accounting. No forced recovery.

Run real repository FatFs and WLAN draft transactions through
the identity-bound arbiter on the existing synthetic RAM disk.
39 original scenarios plus four isolated loss modes: identity
invalidated at backend read, write, flush, or before save.
Each rejects clean success, preserves original draft baseline
and source, rejects USB-labelled takeover and prevents subsequent
backend calls. An in-flight write may already have changed the
medium; this is not atomic power-loss recovery.

43 distinct scenarios per x86-64, AArch64/QEMU and ASan/UBSan
(the four loss runs repeat the normal fixture setup). Native
regressions: storage owner 2102, SD identity 1299, SD owner 136,
owned block 56, WLAN commit 78. Existing FatFs CI script includes
all four loss modes. No physical SD I/O, no hardware identity
or DMA retirement qualification, no live driver integration or
firmware build/installation. WLAN save UI remains disabled.
Next: qualify actual local SD admission and media retirement
without altering existing USB runtime or update paths.
