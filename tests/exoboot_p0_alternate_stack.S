/* SPDX-License-Identifier: GPL-2.0-only */
/* Native Linux test only. The caller already owns a guarded, aligned stack.
 * No reset, register setup, MMU, or board ownership is obtained here.
 * This synchronous leaf-call bridge is not an unwind/exception boundary. */
.text
.p2align 2
.global exo_test_a57_call_on_stack
.type exo_test_a57_call_on_stack, %function
/* uint64_t call(void *top, uint64_t a, uint64_t b, uintptr_t *observed_sp); */
exo_test_a57_call_on_stack:
    stp x19, x30, [sp, #-16]!
    mov x19, sp
    mov sp, x0
    stp x3, xzr, [sp, #-16]!
    mov x4, sp
    str x4, [x3]
    mov x0, x1
    mov x1, x2
    bl exo_p0_native_return
    mov sp, x19
    ldp x19, x30, [sp], #16
    ret
.size exo_test_a57_call_on_stack, .-exo_test_a57_call_on_stack
.section .note.GNU-stack,"",%progbits
