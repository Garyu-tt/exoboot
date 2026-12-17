/*
* Copyright (c) 2018 naehrwert
*
* This program is free software; you can redistribute it and/or modify it
* under the terms and conditions of the GNU General Public License,
* version 2, as published by the Free Software Foundation.
*
* This program is distributed in the hope it will be useful, but WITHOUT
* ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
* FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
* more details.
*
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

.section .text._start
.arm

.extern _reloc_ipl
.type _reloc_ipl, %function

.extern memset
.type memset, %function

.extern _irq_setup
.type _irq_setup, %function

.globl _start
.type _start, %function
_start:
	ADR R0, _start
	LDR R1, =__ipl_start
#ifdef EXO_LD16_HANDOFF
	BL ld16_vector_sample
#else
	CMP R0, R1
#endif
	BEQ _real_start

	/* If we are not in the right location already, copy a relocator to upper IRAM. */
	ADR R2, _reloc_ipl
	LDR R3, =0x4003FF00
	MOV R4, #(_real_start - _reloc_ipl)
_copy_loop:
	LDMIA R2!, {R5}
	STMIA R3!, {R5}
	SUBS R4, #4
	BNE _copy_loop

	/* Use the relocator to copy ourselves into the right place. */
	LDR R2, =__ipl_end
	SUB R2, R2, R1
	LDR R3, =_real_start
	LDR R4, =0x4003FF00
	BX R4

_reloc_ipl:
	LDMIA R0!, {R4-R7}
	STMIA R1!, {R4-R7}
	SUBS R2, #0x10
	BNE _reloc_ipl
	/* Jump to the relocated entry. */
	BX R3

_real_start:
	/* We place our stack in SDRAM. */
	LDR SP, =0x4003F000
	LDR R0, =__bss_start
	EOR R1, R1, R1
	LDR R2, =__bss_end
	SUB R2, R2, R0
	BL memset
#ifdef EXO_LD16_HANDOFF
	BL ld16_vector_save
#else
	BL _irq_setup
#endif
	B .

.globl pivot_stack
.type pivot_stack, %function
pivot_stack:
	MOV SP, R0
	BX LR

#ifdef EXO_LD16_HANDOFF
	/* Keep the entry section and version offsets identical. The BL is
	 * relative even before relocation. No stack or data storage yet.
	 * The relocator uses only R0-R7. memset preserves R8 through R11. */
	.ltorg
	.section .text.ld16_vector, "ax", %progbits
	.arm
	.type ld16_vector_sample, %function
ld16_vector_sample:
	LDR R2, =0x7000E438 /* PMC_BASE + APBDEV_PMC_PWRGATE_STATUS */
	LDR R8, [R2]
	LDR R9, [R2]
#ifdef EXO_LD16_PLATFORM
	/* Observe the same reset bits as checked CPU0 preflight and the
	 * active-cluster selector. No stack and no MMIO writes. Keep bit 1
	 * for ACTIVE_SLOW. An all-ones read poisons that entire sample. */
	LDR R2, =0x60006340
	LDR R3, =0x60007098
	LDR R4, =0x61010001
	.macro ld16_observe_reset dst
	LDR R5, [R2]
	LDR R6, [R3]
	AND \dst, R5, R4
	AND R7, R6, #1
	ORR \dst, \dst, R7, LSL #1
	CMN R5, #1
	CMNNE R6, #1
	MVNEQ \dst, #0
	.endm
	ld16_observe_reset R10
	ld16_observe_reset R11
#endif
	CMP R0, R1
	BX LR
	.type ld16_vector_save, %function
ld16_vector_save:
	/* Only record after relocation and zeroing of the private BSS.
	 * Exception re-entry clears this marker and skips capture. */
	LDR R2, =ld16_vector_pair
	STMIA R2!, {R8, R9}
#ifdef EXO_LD16_PLATFORM
	STR R10, [R2, #4]
	STR R11, [R2, #8]
#endif
	MOV R3, #1
	STR R3, [R2]
	B _irq_setup
#endif
