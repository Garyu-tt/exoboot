# R114 - synchronize MEAPI branch with master

Merge master 463e7590dad5589d6a788b2fbf8e33aaa3f7e73c into R113
9139037ee0f687cf90f0d41a38b2879e32e2ed0b. Before merge the branches
had 243 and 84 unique commits, respectively. Only the firmware workflow
required manual conflict resolution; Nyx Makefile merged automatically.
Preserve upstream source/checksum and linker-map evidence, and retain
local test overlay packaging with exactly the six expected binary
members from the new archive. No change to hardware deployment policy.

Local acceptance: ten P0 model test executables, three local A/B and
watchdog test executables, 16 admin and five package tests PASS.
P0 models cover reservation, readiness, return, bounded wait, power,
BPMP cache, I2C and PMIC. No A57 machine code executed by these tests.
Native ARMv4T build with linker maps PASS. IPL 111036 bytes compressed,
136161 bytes uncompressed; Nyx 603405 bytes. Both size limits pass.
IPL and Nyx hashes unchanged relative to preceding local builds.
New upstream diagnostic components are not evidence of a live A57
launcher or actual x86 Linux boot. Hosted CI and Safe build unverified.
No device deployment, watchdog activation or PMIC writes. Prior
installation block not retried. Master remains unchanged by this merge.
