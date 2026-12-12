/* SPDX-License-Identifier: GPL-2.0-only */
/* AArch64 AAPCS64 call/return witness. No memory accesses or board setup. */
.section .text.exo_p0_native_return,"ax",%progbits
.p2align 2
.global exo_p0_native_return
.type exo_p0_native_return, %function
exo_p0_native_return:
    eor x0, x0, x1
    ror x0, x0, #17
    ret
.size exo_p0_native_return, .-exo_p0_native_return
.section .note.GNU-stack,"",%progbits
