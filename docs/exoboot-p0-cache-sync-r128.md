# R128 - architecture-specific instruction cache synchronization

Add a freestanding AArch64 same-thread code synchronization primitive,
using CTR_EL0 line sizes, DC CVAU, DSB ISH, IC IVAU, DSB ISH and ISB.
Use conservative full maintenance, without IDC/DIC shortcuts. Reference:
https://developer.arm.com/community/arm-community-blogs/b/architectures-and-processors-blog/posts/caches-self-modifying-code-implementing-clear-cache
The caller must own mapped normal memory and ensure the operations are
permitted, with no concurrent writer/executor. This does not implement
cross-core publication, DMA coherence or TLB maintenance.
Replace compiler cache helper in ARM64 Linux mapped witness adapter with
the new architecture primitive. Local strict GCC range tests: 264192
cases including address-space top, plus three refusals PASS. Cortex-A57
freestanding object compiled; objdump confirms the expected instructions.
Local x86-64 mapped-witness syntax compile PASS. Actual ARM64 execution
requires CI. No live Switch operations, firmware deployment, or retry of
blocked installation. No target hardware qualification claimed.
