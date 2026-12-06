# Wide method traps R29
Add an explicit ten-argument protocol callback registration API while
retaining the existing five-argument API. Register arguments remain
RCX/RDX/R8/R9; further arguments are read from RSP+40 onward and checked
before dispatch. Host fixture routes GOP Blt to the real framebuffer
handler and rejects incomplete stack or return into a trap cell.
No guest instruction execution, runtime trap registration or display
presentation. Caller still reserves trap addresses and guest RAM.
