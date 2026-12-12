# R68n56 - guard SD storage management calls

Parent 67726a5f. Guard storage shutdown, generic and vendor
commands, vendor report and direct SD initialization while
the existing Nyx SD FAT registration is protected. Reject
null storage/controller and null report/command buffers.
Keep existing status barrier and storage write policy unchanged.
Non-SD controller admission remains unchanged for valid inputs.
No new command capability or firmware update paths.

16 shutdown and management predicate cases per x86-64,
AArch64/QEMU and ASan/UBSan, extracting actual driver entry
and guard with synthetic idle/shutdown callbacks. Other
management entry guards checked at source level, not executed.
Regression: admission 97, mount 13, diskio 182, FatFs 47,
visual 27, routes 34, MEAPI 240 (234 pass, six skipped).
CI extended. Nyx ARMv4T build 571701 bytes, SHA-256
c4455b6a2bc0f667f5be29f22d2cf8a7bf9765692afd5e9c13ed4c94e93a5a80.
RWX linker warning remains.

This is not a complete controller-level gate. Additional
SD register/diagnostic paths and direct controller APIs still
need audit; DMA retirement and physical identity are unqualified.
Guard remains opt-in; WLAN save is disabled. No target contact,
physical SD test or installation. Next: qualify local admission
and retirement contracts on the synthetic integration fixture.
