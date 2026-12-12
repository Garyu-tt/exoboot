/* SPDX-License-Identifier: GPL-2.0-only */
/* Fixed CI map, not a board memory map or a reset image. The entry is an
 * AAPCS64 function called with a caller-owned stack and return address. */
ENTRY(exo_p0_native_return)
PHDRS
{
    rx PT_LOAD FLAGS(5);
    ro PT_LOAD FLAGS(4);
}
SECTIONS
{
    . = 0x100000;
    .text : {
        KEEP(*(.text.exo_p0_native_return))
        *(.text .text.*)
    } :rx
    . = ALIGN(0x10000);
    .rodata : {
        *(.rodata .rodata.*)
        *(.eh_frame)
    } :ro
    .data : { *(.data .data.*) } :ro
    .bss : { *(.bss .bss.*) *(COMMON) } :ro
    ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0,
        "callable link witness must not claim writable storage")
    ASSERT(exo_p0_native_return == ADDR(.text),
        "native control must be the first executable byte")
    ASSERT(skr_exoboot_p0_witness_v2 >= ADDR(.text) &&
        skr_exoboot_p0_witness_v2 < ADDR(.text) + SIZEOF(.text),
        "V2 witness must be file-backed executable code")
    /DISCARD/ : { *(.comment) *(.note.GNU-stack) *(.note.gnu.build-id) }
}
