/* SPDX-License-Identifier: GPL-2.0-only */
.text
.globl efi_main
efi_main:
    sub $104,%rsp
    mov 96(%rdx),%rax
    mov $2,%ecx
    lea guid(%rip),%rdx
    lea 48(%rsp),%r8
    call *152(%rax)
    test %rax,%rax
    jne fail
    mov 48(%rsp),%rcx
    lea 56(%rsp),%rdx
    call *8(%rcx)
    test %rax,%rax
    jne fail
    mov 56(%rsp),%rcx
    lea 64(%rsp),%rdx
    lea filename(%rip),%r8
    mov $1,%r9d
    xor %eax,%eax
    mov %rax,32(%rsp)
    call *8(%rcx)
    test %rax,%rax
    jne fail
    mov 64(%rsp),%rcx
    mov $4,%eax
    mov %rax,72(%rsp)
    lea 72(%rsp),%rdx
    lea buffer(%rip),%r8
    call *32(%rcx)
    test %rax,%rax
    jne fail
    mov 72(%rsp),%rax
    cmp $4,%rax
    jne fail
    lea buffer(%rip),%rax
    mov (%rax),%eax
    and $0xffff,%eax
    cmp $0x5a4d,%eax
    jne fail
    mov 64(%rsp),%rcx
    call *16(%rcx)
    test %rax,%rax
    jne fail
    mov 56(%rsp),%rcx
    call *16(%rcx)
    test %rax,%rax
    jne fail
    xor %eax,%eax
    add $104,%rsp
    ret
fail:
    mov $1,%eax
    add $104,%rsp
    ret
.p2align 3
guid:
    .byte 0x22,0x5b,0x4e,0x96,0x59,0x64,0xd2,0x11,0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b
filename:
    .short 92,69,70,73,92,66,79,79,84,92,66,79,79,84,88,54,52,46,69,70,73,0
.data
.p2align 3
buffer:
    .space 4
