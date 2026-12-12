/* SPDX-License-Identifier: GPL-2.0-only */
/* Synchronous AAPCS64 call on caller-owned stack. The callback must
 * obey AAPCS64 and return normally. No exception recovery or EL change. */
.text
.p2align 2
.global exo_p0_a64_stack_call_raw
.type exo_p0_a64_stack_call_raw,%function
exo_p0_a64_stack_call_raw:
    stp x19,x30,[sp,#-16]!
    mov x19,sp
    mov sp,x0
    mov x16,x1
    mov x0,x2
    blr x16
    mov sp,x19
    ldp x19,x30,[sp],#16
    ret
.size exo_p0_a64_stack_call_raw,.-exo_p0_a64_stack_call_raw
.section .note.GNU-stack,"",%progbits
