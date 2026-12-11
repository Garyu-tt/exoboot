/* SPDX-License-Identifier: GPL-2.0-only */
/* Linux ARM EABI test syscalls only, never linked in Nyx. */
.syntax unified
.arm
.global _start
.global _exit
.global exo_lab_random
_start:
    bl main
_exit:
    mov r7,#1
    swi 0
1:  b 1b
exo_lab_random:
    push {r7,lr}
    mov r2,#0
    ldr r7,=384
    swi 0
    pop {r7,lr}
    bx lr
