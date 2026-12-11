# R40 - update transaction diagnostics

MA_ACTIVATE retains the R36-R39 status contract and returns a specific ACT_* reason in value A and a numeric detail in B on authenticated failures. Older clients still see ML_DENIED; the new client handles legacy denial without a reason. No automatic retries.

Before any rename, both the candidate and the old image are read, validated and hashed. The transaction retains a numbered old image on successful promotion, verifies the promoted image, and verifies the restored old image on rollback. The code never deletes the recovery copy. The reusable promotion helper has nine injected-failure scenarios including failed restoration and verification. The temporary buffer is bounded to 2 MiB. FAT32 renames are not power-loss atomic; real SD error handling and boot fallback remain unqualified.

Validation: nine modeled C transaction scenarios, 13 Python MEAPI tests, git diff --check, ARM Nyx build 518989 bytes. Existing compiler/linker warnings remain. R38/R39 host artifacts preserved. No device communication, staging, activation, reload or hardware test performed in this revision. R37 cannot expose these new diagnostics; the original R38 activation denial remains unresolved.
