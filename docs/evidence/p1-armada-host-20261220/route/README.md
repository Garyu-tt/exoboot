<!-- SPDX-License-Identifier: MIT -->
# Native display route candidate

This standalone C11 selector accepts metadata from a trusted host adapter. It performs no discovery, I/O, allocation, import, waits, ownership transfer, display programming or commit. It has no new system dependencies and is outside the current Exoboot build. The existing NVIDIA backend stays unchanged.

The motivation is [Armada on Switch, Mesa 1070–1071](https://github.com/ETCHDEV/armada/tree/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch/packages/mesa/patches). A renderer and a display may belong to separate DRM devices. Bus type and driver name cannot establish that a specific buffer can be shown.

## Contract

* Call `p1_native_output_route` under the host's serialized ownership and topology guard. All nonzero 64-bit identity tokens refer to immutable, live caller records. Never recycle them while evidence can survive. Bind the epoch to the ownership, device, topology and capability snapshot. Use canonical physical IDs plus unique open-file identities. A render node and its primary sibling may represent the same device. Lack of modesetting permissions on one fd says nothing about the renderer's KMS capability.
* An existing NVIDIA stream can only yield `P1_ROUTE_KEEP_STREAM` for the supplied binding. Include its owner, display, stream, output layer and exact native state. KMS candidates are ignored. Missing binding data, foreign or unknown ownership, or a stale binding under a free owner yields `P1_ROUTE_NONE`. Keep any existing owner intact on refusal.
* With ownership explicitly free, supply a complete inventory of up to 64 distinct potential paths for this frame. Only local KMS is eligible when the physical renderer has KMS. Split KMS requires confirmed absence and a different physical device and open file. Unsupported or disconnected routes can be ruled out by a definite NO in header order. Leave later facts UNKNOWN and all proof statuses unset. A failed operation is an error, never a negative capability. Contradictions, incomplete observations, duplicate paths and multiple eligible routes cause refusal.
* Bind `frame` to the content generation and `layout` to all backing objects, dimensions, planes, pitches, offsets, sizes and format details. Check the exact fourcc/modifier pair on this plane, even for negative format evidence. LINEAR needs an explicit known zero. Record the current active connector/CRTC, available compatible plane and unchanged mode. Bind `properties` to the full immutable atomic request including crop, destination, rotation, color and blending. Use an interned record with exact equality, never a truncated hash.
* Store separate by-value evidence for actual import and framebuffer creation, synchronization, and a successful atomic TEST_ONLY with no modeset allowed or requested. Every key must match the final state. The sync record must cover producer readiness and safe release before buffer reuse, either via explicit fences or verified implicit ordering end to end. TEST_ONLY cannot supply a release fence or prove eventual presentation.
* Before use, refresh the snapshot and call `p1_native_output_route_current` under the same guard. A false result invalidates the plan. The helper cannot detect a stale record the adapter relabels as current, establish rights or protect against changes outside that guard. The adapter still owns teardown and failure handling.

## Synthetic checks

Run from this directory in a shell with `set -eu`. The two host compilers, static AArch64 under QEMU user mode and the sanitized host test each reported `native-output-route PASS checks=313`. No graphics device or physical ARM execution was involved.

```sh
set -eu
export TMPDIR="$PWD"
mkdir -p build
set -- -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow -Wstrict-prototypes native-output-route.c test-native-output-route.c
for cc in gcc clang; do
 nice -n 18 "$cc" "$@" -o "build/test-$cc"
 nice -n 18 "./build/test-$cc"
done
nice -n 18 aarch64-linux-gnu-gcc "$@" -static -mcpu=cortex-a57 -mno-outline-atomics -o build/test-a57
nice -n 18 qemu-aarch64 -cpu cortex-a57 ./build/test-a57
nice -n 18 clang "$@" -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -o build/test-sanitized
nice -n 18 ./build/test-sanitized
```

Files use SPDX MIT, matching Exoboot's host-only `tools/p1/native-output-device.h` and `native-presenter-geometry.c`. This is independent code with no imported implementation or third-party headers.
