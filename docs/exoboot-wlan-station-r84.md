# R84 - standalone restricted WPA2 station core

Parent 90345aa5. Extract upstream station configuration from the
handshake fixture into a reusable module. Admit an explicit RSN
PSK/CCMP single pairwise and AKM suite, no mandatory PMF or PMKID
and only supported IE lengths. Use the upstream parser. Copy
callback table into upstream-owned memory; callback context remains
caller-owned. Stage association IE before committing caller output.
No radio or real credential provider. This restricted subset
does not implement WPA3, transition mode, or mandatory PMF.

Add optional fourth output argument to ARMv4T build script:
a station-only relocatable object rooted in station and runtime
entry points plus upstream PMK/association/EAPOL entry points.
Section GC removes unused upstream code. Verify ELF v4T and absence
of authenticator/test entry symbols. 45562 text, 0 data, 3676 BSS
bytes, excluding arena and final libc/libgcc dependencies.
Not a complete Nyx binary or deployed component. Wall time and
other libc/libgcc symbols remain unresolved. No hardware change.

5955 RSN policy checks per run, five ARMv4T/QEMU runs and one
native x86-64 run (35730). 80 ARMv4T and three native handshake
scenarios PASS with the extracted client, plus public vector
checks on ARM. MEAPI 234 passed, six skipped. Existing host
build recipe updated; remote CI not checked. No production
Nyx link, physical device contact, firmware activation or
hardware key installation. Hardware transport still unqualified.
