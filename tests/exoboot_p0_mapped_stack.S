/* SPDX-License-Identifier: GPL-2.0-only */
/* Linux process test only, synchronous AAPCS64 bridge. */
.text
.p2align 2
.global exo_test_mapped_v2_stack
.type exo_test_mapped_v2_stack,%function
exo_test_mapped_v2_stack:
    stp x19,x30,[sp,#-16]!
    mov x19,sp
    mov sp,x0
    mov x16,x1
    mov x0,x2
    mov x1,x3
    mov x2,x4
    mov x3,x5
    blr x16
    mov sp,x19
    ldp x19,x30,[sp],#16
    ret
.size exo_test_mapped_v2_stack,.-exo_test_mapped_v2_stack
.section .note.GNU-stack,"",%progbits
