/* SPDX-License-Identifier: GPL-2.0-only */
/* Resolve Block I/O for the boot device and disk, then read one sector
 * from each. Guest checks bytes and returns zero only on success. */
.text
.globl efi_main
efi_main:
    sub $72,%rsp
    mov 96(%rdx),%rax
    mov %rax,56(%rsp)
    mov $2,%ecx
    lea guid(%rip),%rdx
    lea 48(%rsp),%r8
    call *152(%rax)
    test %rax,%rax
    jne fail
    mov 48(%rsp),%rcx
    mov 8(%rcx),%rax
    mov (%rax),%edx
    mov $1,%r8d
    mov $2048,%r9d
    lea buffer(%rip),%rax
    mov %rax,32(%rsp)
    call *24(%rcx)
    test %rax,%rax
    jne fail
    lea buffer(%rip),%rax
    mov (%rax),%eax
    cmp $0x5a5a5a5a,%eax
    jne fail
    mov 56(%rsp),%rax
    mov $4,%ecx
    lea guid(%rip),%rdx
    lea 48(%rsp),%r8
    call *152(%rax)
    test %rax,%rax
    jne fail
    mov 48(%rsp),%rcx
    mov 8(%rcx),%rax
    mov (%rax),%edx
    mov $1,%r8d
    mov $512,%r9d
    lea buffer(%rip),%rax
    mov %rax,32(%rsp)
    call *24(%rcx)
    test %rax,%rax
    jne fail
    lea buffer(%rip),%rax
    mov (%rax),%eax
    cmp $0x6b6b6b6b,%eax
    jne fail
    xor %eax,%eax
    add $72,%rsp
    ret
fail:
    mov $1,%eax
    add $72,%rsp
    ret
.p2align 3
guid:
    .byte 0x21,0x5b,0x4e,0x96,0x59,0x64,0xd2,0x11,0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b
.data
.p2align 3
buffer:
    .space 2048
