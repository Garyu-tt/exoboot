# Firmware and interoperability gate

This stage builds Exoboot with the upstream devkitPro ARM toolchain, including
the existing Nyx targets, verifies upstream size bounds and saves the output.
A separate wire test compiles Exoboot's actual producer with the independently
implemented Skrillex receiver at pinned commit 4c0cd20f48f18ae1f24ddd89e45b9fe82fcc8c51.
It tests distinct machines, no code-byte mutation, invalid version and stale slot.
The toolchain container uses a dated tag, not an immutable digest; compiler
version and firmware hashes are recorded. No physical device is touched.
Firmware artifacts are experimental and not approved for installation.
A real BPMP-to-A57 launcher, board initialization and runtime image placement
still require implementation and hardware validation.
