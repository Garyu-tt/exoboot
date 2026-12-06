# Linux EFI compatibility probe R41
Use an unmodified Ubuntu amd64 distribution kernel retrieved via the
runner's signed APT repository. Log the exact package version and
kernel SHA-256; no kernel binary is committed. Verify the Linux HdrS
signature and x64 EFI PE metadata, then try the existing inspector,
mapper and context. If accepted, execute bounded reference Skrillex
instructions (4096 iterations) and report the first stop, service
status, RIP and retired count. No fallback to a different CPU and
no relaxation of PE checks. A diagnostic stop is an expected result,
not a Linux boot success. No initrd, boot arguments, real runtime
services, paging changes or ExitBootServices continuation. Trusted
fixture only; RWX guest RAM is not a production sandbox.
