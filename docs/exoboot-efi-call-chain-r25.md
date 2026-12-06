# EFI call chain R25
Compose binary system/boot-services tables in reserved guest RAM,
synthetic AMD64 registers and return stack, trap marshalling and the
real memory service dispatcher. Exercise page allocation/free, memory
map buffer query and retrieval, stale key rejection, exit and disabled
services after exit. The fixture reads the function pointer from the
guest table for every call. No guest instructions are executed; runtime
services pointer is an inert fixture address, not a callable table.
No Skrillex linkage or actual UEFI compliance claim.
