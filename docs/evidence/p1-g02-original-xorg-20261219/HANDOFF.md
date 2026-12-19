# G02 — original Ubuntu Xorg, physical Switch, 2026-12-19

## Confirmed predecessor
G01 image checkpoint 5367b511f963c547c9febd0818eb35d8ba51c94b; physical LCD visibility subsequently confirmed directly by the owner (3ea1eeaf96990574d8ddfb0908021762ae739d64). No photo was supplied. G01 terminated intentionally at 17:52:34 UTC, raw 143; its complete 198-file archive is preserved (833731 bytes, SHA256 9112b556d9d08d084df8a23f0417420e481f55ec3f29ae35a11654a7dbc4f508).

Native10 full 147-command build evidence: accc0210a094d6c1765e8da3bcf8ad1091f7e7cf. Physical numeric/off/on controls passed on Switch 17:58:40–17:58:43 UTC; batch status 0. No full guest native10 qualification inferred from these controls.

## Exact G02 attempt
One launch, serial command 0202. Actual process observed at 18:21:11 UTC:
- start UTC 2026-12-19T18:20:39Z; runner 19183, proc start tick 15725568; supervisor 18667, memory observer 19190.
- host boot ID unchanged: 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6.
- /run/p0/p1-stock-gpu-g02-01/sample-g02
- native10 runner SHA256 cd32e97080de35df18d316bea0800e2728193ddac596a7fdf4a6c557a1eadce0; source 212fe0ea3f0a2e3991fc3c0904e645c66b532a04; builder c7ca0feda86b6cb86e9f4724618ed055da66d092.
- Reused native09 shared libraries with identical native10 file digests; entire native09 manifest and legacy EGL/VirGL seals physically verified.
- Kernel SHA256 fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be, unchanged Ubuntu 6.8.0-151-generic.
- G02 initrd SHA256 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 (9015808 bytes). Original diagnostic stock-module cpio payload retained byte-for-byte, with a separate appended diagnostic cpio; no Ubuntu kernel/module/package patches.
- Original compressed root SHA256 91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f (682305938 bytes, mode 444). Source confirms --disk-zstd without --disk-cow is read-only. No network or input forwarding for this isolated Xorg gate.
- 1536 MiB guest RAM, 8e9 retired/1.1e6 calls/14400 s wall bounds, preserved CMA and capture/evidence reserve. Final general memory 2051088 KiB, required 2015232, margin 35856.
- Removed only two redundant RAM wire.b64 files, after current exact hash comparison with the preserved laptop wire copies and verified decoded binary hashes: S30 25250872 bytes, e87f5425610a991d7be08134e43c0b76f77eefa27a56946010ea0b5945719a44; EGL 21779424 bytes, 9dd6fce8aae9ae6ea792383f024dc21bc3470d848db7955b1c4888ea9733a490. No SD, slot A, IPL, stock root or runtime library changes.
- Pinned launcher (1e6b288a35d0e038f25dc59bc03ade0e5343e810): SHA256 f9562cba03c0c2941b8ec45629d0f0f9cd7c19622e18030043fe3e563176b749. Syntax checked on WSL and physical BusyBox; physical preflight status 0.

## Current live observation (not a completion)
At 18:28:55 UTC: 472670587 retired, 58180 calls; no terminal fault or raw/end records. Native presenter opens NVIDIA Tegra X1 (rev B), 720x1280 rotated 90 degrees. Capture configured, no new G02 frame claimed. Fixed-cache diagnostics v2: 214597908 lookups, 31796984 misses, 31699479 PC misses (99.693% of misses), 67382 overflow executions. This supports investigating address-tag misses/cache residency rather than slot overflow; it does not by itself distinguish capacity from conflict misses.

Physical host HTTP endpoint bound to USB only, read-only log allowlist, port 26398; server PID 19268. Bounded laptop WSL observer launched once at 18:23:55 UTC, PID 79380 start tick 9813648, 60s interval, up to 245 observations/14700s. Verify actual identity and fresh logs before any operation; do not restart on ambiguous transport failures.

Laptop directory: Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-g02-prep-2645-01. Read observation-loop-01/latest.json and raw tails; serial receiver remains serial-11-ncm-wsl, last queued command 0206 at this checkpoint.

## Next stages
The fixed sender g02-send-once.sh (228f734f0f3dabbae1276e2f8ef954a2fec492a5; SHA256 03b115a931b9bee86c60b1736fa63cf421513461cd4f038fb6852f9c32a071ef) is staged on physical host under /run/p0/p1-stock-gpu-g02-01/guest-controls-01. Syntax and exact physical argv checks passed. It has not sent any guest input. Nonce 07bb8ffa632a4356a37262f90aea9920. Only after a fresh actual skrillex-stock-gpu# prompt, P1GPU driver pass and exclusive empty input ownership, use fixed phases readiness, xorg-start, status, clients. Check observed complete serial length, digest and host uptime per sender contract; no retry of uncertain write. Marker phase is optional (G01 already proved pixels). For client phase require actual status marker, not echoed input. Readiness uses stock RO ext4 and original Xorg -help; xorg-start starts original Xorg, clients uses original xdpyinfo and xmessage with Xauthority in guest tmpfs. Capture and panel observation remain separate gates.

Read-only offline stock image verification: CONFIG_VIRTIO_BLK=y, CONFIG_VIRTIO_MMIO=y, CONFIG_EXT4_FS=y, CONFIG_JBD2=y. Original xauth, xdpyinfo, xmessage, xsetroot present. Original kwin_wayland, kwin_wayland_wrapper, plasmashell, startplasma-wayland, dbus-run-session, sddm and Xwayland present; kwin_x11 not found at /usr/bin or /usr/lib. Xorg is intermediate; use stock Wayland path for Plasma if appropriate. No need to install or patch guest packages.

Unconfirmed: G02 driver binding, original Xorg session, visible G02 graphical client, Plasma and guest accelerated 3D. Preserve G02 process while progressing; if terminal failure occurs, archive exact logs and repair at Skrillex/platform layer.
