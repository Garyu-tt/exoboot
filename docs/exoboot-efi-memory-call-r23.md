# Marshaled EFI memory calls R23
Dispatch boot service slots AllocatePages, FreePages, GetMemoryMap and
ExitBootServices with 64-bit EFI status values and checked guest RAM
pointers. Caller provides marshaled arguments, identity mapped RAM and
a trusted memory map with reserved firmware ranges. Allocation ownership
prevents freeing preexisting reserved pages. Map output spans are
preflighted and nonoverlapping. Buffer-too-small updates required size.
Whole-page allocations only; MaxAddress, pool and partial free absent.
No guest CPU instruction trap, calling convention, boot-table update,
page-table translation or execution. Serialized trusted host context
and immutable RAM mappings required. Depends on R21 memory model #62.
