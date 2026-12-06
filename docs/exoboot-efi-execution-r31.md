# Reference CPU execution R31
Depends on #77. A real MinGW PE32+ EFI application executes AMD64 machine
instructions under the independent Unicorn reference CPU. Shared guest
RAM contains the actual Exoboot system and console tables. The guest
performs an indirect call through ConOut->OutputString; a pre-instruction
hook invokes the existing Exoboot context router, then resumes guest
execution. Success requires the exact text marker in the host console
grid, one real service call and a successful return to firmware.
Bounded instruction visits, trap page and run segments. Only the bundled
trusted test fixture is supported. RWX reference RAM is not a security
boundary or production sandbox. Unicorn is a test-only external dependency,
not the deployment CPU and not Skrillex. No source copied across projects,
no physical console or OS boot. CI must prove this regression before
claiming execution. The native Skrillex integration remains separate.
