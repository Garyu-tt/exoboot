# EFI Simple Text Output R28
Fixed 80x25 host-owned character/attribute grid and serialized guest
mode/interface. ASCII UTF-16LE strings, CR/LF/BS, scrolling, cursor,
attributes, query/set mode, reset, clear and visibility. Register methods
through the R27 router; fixture exercises synthetic AMD64 call state.
No Unicode beyond ASCII, text input, WaitForKey, physical renderer,
host terminal output or actual guest instruction execution.
