# Independent review of the P0 firmware receipt correction

Reviewer: root, separate from the author/build operator.
Verdict: **APPROVE_MEASURED_RECEIPT_CORRECTION**.

The tracked patch changes only three expected firmware SHA256 values and the
cache image byte count in the existing workflow, their two matching cache
source-test expectations, and documentation. No production source, build
feature, runtime digest, admission condition or workflow step is removed or
relaxed. Historical B130 receipts and trial records remain intact.

The reviewer read the original failed CI and independent successful CI
measurements, including matching checkout, image digest, arguments and
standard Profile14 BIN identity. The saved source comparison has no changed
files. Local Git confirms that changes from the P0 policy implementation to
`47862dbe` are confined to documents/continuity. All five recorded production
file hashes match their actual checked-out files.

For diagnostic and cache-v3, the reviewer inspected the complete isolated
build driver and ledger, checked the exact bytes and SHA of all four compiler
logs, and independently read back all eight BIN/ELF files on Yoda. Each actual
size/hash matches the ledger. Both clean pairs match for BIN and ELF; map
files differ in their build-directory paths and are not claimed identical.
The ledger SHA is
`d93d5e576f322ff13081b15c721d0878fecff27242cf2a7f15fac22145e081aa`.
All four builds returned zero and passed their recorded structural checks;
the 23 existing warnings per build are retained, not suppressed.

The driver verifies the previously pinned helper and ten toolchain files,
requires fresh build/output directories, strips inherited make/feature
overrides and checks the actual compiled legacy-mode flags. The three
affected source-contract tests passed; the reviewer checked their receipt
and exact log hash without rerunning them. `git diff --check` is clean.

This approval concerns measured build receipts. It is not a later GitHub CI
completion verdict, firmware deployment approval, direct-boot qualification
or a physical Linux guest-shell result. The currently protected A and common
IPL are outside this patch and remain unchanged.
