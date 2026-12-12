# R134 - integrate upstream P0 geometry

Accepted R133 ARM64 run 49014561425, job 150761495634.
Actual hosted profiles: 64 KiB stack, 124 KiB backing; 16 KiB stack,
76 KiB backing; both use 12 KiB of modeled page tables. Both pass
32 native fixed guest executions and 64 refusal/mismatch scenarios.
Changed stack extent remains 3936/1712/1712 bytes (lower bound).

Merge master c4f5eb338191a35a8d68b64053ea0e41d62234e6
(PRs #193 through #199). Preserve both callable workflow suites and
the upstream ARM32 BPMP artifact validation. Cross-check parsed ELF
geometry against the upstream fixed-image claim validator, including
a rejected RO entry. No physical Switch run or deployment.
