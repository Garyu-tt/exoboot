/* SPDX-License-Identifier: GPL-2.0-only */
/* Linux user-mode QEMU test entry point; never included in Nyx. */
.syntax unified
.arm
.global _start
.type _start,%function
_start:
    bl exo_test
    mov r7,#1
    swi 0
1:  b 1b
.size _start,.-_start
