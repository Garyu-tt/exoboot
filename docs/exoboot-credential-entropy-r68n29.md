# R68n29 - bounded credential entropy provider contract

Baseline 7d823bbb. Offline C interface compatible with iv_random
for a single 16-byte salt. Trusted supervisor supplies exclusive
ownership, clock readiness, qualified entropy and bounded I/O
observations. Start, poll and collect are separate callbacks.
Collect only after backend reports fully retired completion.
Bound polling to 1..256 calls. This bounds iterations, not elapsed
time: all callbacks must themselves be bounded. No actual SE
register access or driver binding. Existing BDK se_rng_pseudo
and unbounded OP_DONE wait remain unchanged.

Any failure after start attempt latches provider FAULT. No retry,
reset or DMA reclamation is attempted. Backend owns persistent DMA
storage and must independently qualify recovery before reuse.
No caller output published on failure, temporary sample wiped.
Reject all-zero or immediately repeated sample as simple stuck
output checks, not entropy estimation or certification. Previous
salt retained for comparison. No fallback RNG. Caller serializes
all calls, maintains provider lifecycle and supplies trusted
evidence; this model is not a security boundary against untrusted
firmware. No real passwords or random hardware operations.

65869 enumerated cases each on x86-64, AArch64/QEMU and ASan/UBSan:
all 256 poll budgets times 257 completion delays, 32 initial
gate combinations, failure cases, gate loss, repeated samples,
busy state and length bounds. Existing Mbed TLS memory/verifier
260 scenarios pass, MEAPI 239 tests (233 passed, six skipped).
CI extended. No Nyx build, console contact, installation or
activation. Next: qualify target SE completion and ownership
without changing the existing USB provider; evaluate safe
device-local key storage separately.
