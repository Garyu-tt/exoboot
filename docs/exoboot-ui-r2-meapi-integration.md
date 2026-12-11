# UI R2 / Native MEAPI R50 integration

Merge parents: local Native MEAPI 1487f3ce, GitHub PR #122 head 2b67eb19. Resolve shared visual/editor conflicts in favor of the current UI R2 (eight routes, staged configuration, compact theme/clock editors, native tools). Earlier Obsidian twelve-route shell, separate EZ and Recovery pages and earlier editor layouts are superseded rather than combined. Existing bootloader fallback and profile path logic are retained. The Management page now contains manual MEAPI session and live status. Preserve remote pointer and virtual Joy-Con arbitration, boot journal confirmation, passive USB polling and provisioning, existing authenticated protocol and transport. Remote power preflight additionally checks unsaved interface settings. Keep local UI R2 save/discard and focus callbacks.

Validation: 25 UI source tests (48 route references), 5 visual/boot-logo tests (R2 geometry replaces obsolete 12-route geometry assertions), C config-commit fault matrix, 43 Python MEAPI tests, nine C regression executables including 200 simulated sessions and 7373 screenshot chunks, ARM build. Prior 67 remote CI checks refer to the PR parent, not this merge. Hardware acceptance not performed. R51 reconnect not yet implemented. Existing firmware activation issue remains. Safe and main not modified.

hekate.bin: 108932 bytes; SHA256 67f76b57c0755457e6fdfff5368ec4aead1ab7aa953fa51eee28cffcb1ccefcf
hekate_unc.bin: 133473 bytes; SHA256 d8a57b9a8a6b67120c247c62c902549ac2b4db06b2d871217787c4fd685571a9
nyx.bin: 523505 bytes; SHA256 c6155badd5676af3ce4a004da6c0535422f55cb005fe7736da047ae61f4c6d06
