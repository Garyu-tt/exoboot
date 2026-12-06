/* SPDX-License-Identifier: GPL-2.0-only */
.text
.globl efi_main
efi_main:
    sub $104,%rsp
    mov %rdx,88(%rsp)
    mov 48(%rdx),%rcx
    lea 80(%rsp),%rdx
    call *8(%rcx)
    test %rax,%rax
    jne fail
    mov 80(%rsp),%eax
    cmp $0x00410000,%eax
    jne fail
    mov 88(%rsp),%rax
    mov 96(%rax),%rax
    lea guid(%rip),%rcx
    xor %edx,%edx
    lea 80(%rsp),%r8
    call *320(%rax)
    test %rax,%rax
    jne fail
    mov 80(%rsp),%rcx
    lea pixel(%rip),%rdx
    xor %r8d,%r8d
    xor %r9d,%r9d
    xor %eax,%eax
    mov %rax,32(%rsp)
    mov $1,%eax
    mov %rax,40(%rsp)
    mov %rax,48(%rsp)
    mov $3,%eax
    mov %rax,56(%rsp)
    mov $2,%eax
    mov %rax,64(%rsp)
    xor %eax,%eax
    mov %rax,72(%rsp)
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
    .byte 0xde,0xa9,0x42,0x90,0xdc,0x23,0x38,0x4a,0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a
pixel:
    .byte 0x12,0x34,0x56,0
