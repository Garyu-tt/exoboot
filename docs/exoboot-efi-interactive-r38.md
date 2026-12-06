# Interactive EFI context R38
Bind Simple Text Input and fixed GOP to reserved guest metadata, publish
ConIn with updated System Table CRC, allocate a framebuffer from the
guest memory map and register all three GOP methods including ten-arg
BLT. A trusted AMD64 PE reads an injected key through ConIn, locates GOP,
and fills a rectangle. Host checks exact pixels and the consumed queue.
Reference and native AArch64 QEMU regression. No physical input/display,
event scheduler, arbitrary guest support, or Switch firmware deployment.
Binding must occur before first instruction; discard context on failure.
