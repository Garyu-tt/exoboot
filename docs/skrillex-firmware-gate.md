# Firmware and interoperability gate

This stage builds Exoboot with the upstream devkitPro ARM toolchain, including
the existing Nyx targets, verifies upstream size bounds and saves the output.
A separate wire test compiles Exoboot's actual producer with the independently
implemented Skrillex receiver. The exact receiver commit comes from the
[firmware gate workflow](../.github/workflows/skrillex-firmware.yml); record it
from the raw checkout log alongside the Exoboot source revision.
It tests distinct machines, no code-byte mutation, invalid version and stale slot.
The toolchain container uses a dated tag, not an immutable digest; compiler
version and firmware hashes are recorded. No physical device is touched.
Firmware artifacts are experimental and not approved for installation.
The archive contains `BUILD_INFO.txt` with the checked-out Exoboot commit,
workflow run and compiler, and `SHA256SUMS` for the three binaries. Run
`sha256sum --strict --check SHA256SUMS` in the extracted artifact directory
to check file integrity. These records are not a hardware result or signature.
A real BPMP-to-A57 launcher, board initialization and runtime image placement
still require implementation and hardware validation.

## Separate evidence levels

- **Firmware build:** record the Exoboot source tree, toolchain version, size
  checks, firmware hashes and artifact link. Building BPMP and Nyx is not
  evidence that they start Skrillex on a device.
- **Host wire:** record the Skrillex pin and the V1 producer/receiver result.
  This confirms the selected path and trailer bytes only, not ownership of
  any target memory or a guest instruction retiring.
- **Physical target (not yet qualified here):** the first useful comparison
  needs an unchanged native-disabled baseline, the selected launch profile,
  a launch-bound reservation and entry observation, and a verified native
  recovery path. A host, QEMU or ARM64 runner is not a substitute. Do not
  mark target acceptance from either of the checks above.

For the disabled native path and what the V1 trailer does and does not carry,
see [Optional Skrillex mode](skrillex-mode.md).
