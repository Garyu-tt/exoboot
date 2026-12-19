# Native08 physical CPU control pins

Pin-only update of the seven-control dispatcher from the accepted native08 audit. Audit SHA256 `da3b7a485d6b806beda19d45c6b26c6e9b7a6996ce1a08b3463dbf9319c8b94b`. Source64c5419, builder4ba150e7, all132 build commands and31 expected negative controls audited. Every standalone control is a full-profile static AArch64 ELF with exact size/hash and compilation provenance. The dense cache control additionally uses the runtime density configuration.

The dispatcher is independently guarded by exact closed S34 identity, observed raw status/end, all former owners absent, no guest process, SHA256 seals, bounded resource admission and a single-use marker. It uses self-renice before forking, so the missing BusyBox nice applet is not needed. The unchanged offline suite passes109checks after pinning; this is not physical execution. Real CPU results will be recorded separately.

Fresh physical preflight at12:55:26Z confirmed the same Switch boot, S34 closed raw3/end02:08:47Z, allfour recorded owners absent, MemFree2532928KiB, CmaFree515072KiB, swap0. No old guest was restarted. The full S34 COW and logs were already preserved on owner laptop and Yoda server.
