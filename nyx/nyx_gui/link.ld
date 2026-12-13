ENTRY(_start)

SECTIONS {
	PROVIDE(__ipl_start = NYX_LOAD_ADDR);
	. = __ipl_start;
	.text : {
		*(.text._start);
		KEEP(*(._ipl_version));
		*(.text._irq_setup);
		*(.text*);
	}
	.data : {
		*(.data*);
		*(.rodata*);
	}
	. = ALIGN(0x10);
	__ipl_end = .;
	.bss : {
		__bss_start = .;
		*(COMMON)
		*(.bss*)
		__bss_main_end = .;
	}
	/* Lab storage is a distinct NOLOAD lease after ordinary BSS.  Its input
	 * alignment is applied only when the lab section is present, leaving the
	 * default image and __bss_end unchanged.  Startup still clears the whole
	 * interval through the final __bss_end symbol. */
	.r228_lab_bss (NOLOAD) : {
		__r228_lab_start = .;
		/* Keep the 4096-aligned image first so the lease has no hidden
		 * inter-object padding.  The catch-all makes any new lab object
		 * fail the exact-size assertion below. */
		*(.r228_lab_bss.image)
		*(.r228_lab_bss.job)
		*(.r228_lab_bss.*)
		__r228_lab_end = .;
	}
	__bss_end = .;
	ASSERT(__bss_end <= 0x82000000, "Nyx BSS overlaps the heap boundary")
	ASSERT(__r228_lab_start >= __bss_main_end, "R228 lab storage overlaps ordinary BSS")
	ASSERT(__r228_lab_end == __r228_lab_start ||
	       (__r228_lab_start & 0xfff) == 0,
	       "R228 lab storage is not page aligned")
	ASSERT((__r228_lab_end - __r228_lab_start) <= 0x202000,
	       "R228 lab storage exceeds its bounded lease")
	ASSERT(__r228_lab_end == __r228_lab_start ||
	       (__r228_lab_end - __r228_lab_start) == 0x20059c,
	       "R228 lab storage layout does not match image plus 1436-byte job")
}
