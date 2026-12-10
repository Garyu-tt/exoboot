/* SPDX-License-Identifier: GPL-2.0-only */
ENTRY(meapi_probe_entry)
SECTIONS {
    . = 0;
    .text : {
        KEEP(*(.text.entry))
        *(.text .text.*)
        *(.rodata .rodata.*)
    }
    .data : { *(.data .data.*) *(.got .got.*) }
    .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) }
    ASSERT(meapi_probe_entry == 0, "entry must be first byte")
    ASSERT(SIZEOF(.data) == 0, "no writable static data or GOT")
    ASSERT(SIZEOF(.bss) == 0, "no zero-init dependency")
    ASSERT(SIZEOF(.text) <= 8192, "probe image budget")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
