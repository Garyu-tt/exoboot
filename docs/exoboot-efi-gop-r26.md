# Fixed-mode GOP R26
Serialize GOP interface, mode and mode information for one linear BGRX8888
guest framebuffer. QueryMode returns pool-owned mode information;
SetMode(0) clears the reserved framebuffer. Checked guest RAM, explicit
framebuffer reservation, no physical GPU or display output. Blt remains
unsupported; no mode switching, runtime CPU trap, or full GOP compliance.
Caller must reserve and separate all protocol objects and framebuffer
before service initialization and maintain stable mappings.
