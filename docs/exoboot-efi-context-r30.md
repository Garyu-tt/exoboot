# Unified EFI bootstrap context R30
Prepare one identity-mapped AMD64 RAM arena, reserve metadata and stack,
stage PE image at preferred base or relocated address, publish boot and
system tables, Loaded Image, Device Path and Simple Text Output, and
produce initial RIP/RSP/RCX/RDX for the image entry. A single routing
function returns handled/not-handled/returned/error to an external CPU
runtime. Fixture uses synthetic CPU register state and a minimal PE.
No real runtime services, executable mapping permissions, paging,
hardware setup, input/media/GOP binding or actual guest instructions.
The runtime pointer is an inert placeholder. All buffers must be
disjoint and the context must remain at a stable address. Failed
initialization may modify RAM; discard it. No console deployment.
