/* SPDX-License-Identifier: GPL-2.0-only */
/* Genuine AMD64 EFI entry point: call SystemTable->ConOut->OutputString
 * through guest pointers; return its EFI_STATUS to firmware. */
.text
.globl efi_main
efi_main:
    mov 64(%rdx), %rcx
    lea message(%rip), %rdx
    sub $40, %rsp
    call *8(%rcx)
    add $40, %rsp
    ret
.p2align 1
message:
    .short 69,88,79,95,69,70,73,95,69,88,69,67,95,79,75,0
