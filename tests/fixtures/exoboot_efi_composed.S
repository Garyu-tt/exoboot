/* SPDX-License-Identifier: GPL-2.0-only */
.text
.globl efi_main
efi_main:
    sub $72,%rsp
    mov %rcx,48(%rsp)
    mov %rdx,56(%rsp)
    call fs_main
    test %rax,%rax
    jne done
    mov 48(%rsp),%rcx
    mov 56(%rsp),%rdx
    call interactive_main
    test %rax,%rax
    jne done
    mov 56(%rsp),%rax
    mov 96(%rax),%rax
    mov %rax,56(%rsp)
    mov $2,%ecx
    lea block_guid(%rip),%rdx
    lea 48(%rsp),%r8
    call *152(%rax)
    test %rax,%rax
    jne done
    mov 48(%rsp),%rcx
    mov 8(%rcx),%rax
    mov (%rax),%edx
    mov $16,%r8d
    mov $2048,%r9d
    lea block_buf(%rip),%rax
    mov %rax,32(%rsp)
    call *24(%rcx)
    test %rax,%rax
    jne done
    lea block_buf(%rip),%rax
    mov (%rax),%eax
    cmp $0x30444301,%eax
    jne fail
    mov 56(%rsp),%rax
    mov $4,%ecx
    lea block_guid(%rip),%rdx
    lea 48(%rsp),%r8
    call *152(%rax)
    test %rax,%rax
    jne done
    mov 48(%rsp),%rcx
    mov 8(%rcx),%rax
    mov (%rax),%edx
    mov $1,%r8d
    mov $512,%r9d
    lea block_buf(%rip),%rax
    mov %rax,32(%rsp)
    call *24(%rcx)
    test %rax,%rax
    jne done
    lea block_buf(%rip),%rax
    mov (%rax),%eax
    cmp $0x6b6b6b6b,%eax
    jne fail
    xor %eax,%eax
done:
    add $72,%rsp
    ret
fail:
    mov $1,%eax
    jmp done
.p2align 3
block_guid:
    .byte 0x21,0x5b,0x4e,0x96,0x59,0x64,0xd2,0x11,0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b
.data
.p2align 3
block_buf:
    .space 2048
