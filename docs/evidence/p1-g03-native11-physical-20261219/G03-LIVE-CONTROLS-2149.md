# G03 running: Xorg controls staged, 2026-12-19 21:49 UTC

Native11 is unchanged; G03 was launched once at 21:35:29Z. No reboot, relaunch, CPU rebuild, guest input or capture signal this cycle.

## Fresh physical owner and progress
Serial-12 command 0012 at 21:45:22Z verified Switch boot 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6, actual ld-linux runner PID 24731/start tick 16894479 state R, exact live argv match. argv.nul SHA256 2cef41a060d2ff836a2849dd9d57492f7e8a98e79fd9cb53381ab8122ae64bdd; launcher SHA256 e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463. No raw/end. 556791698 retired, 68478 calls, accounting-fault=0. Presenter actually opened NVIDIA Tegra X1 (rev B), native=720x1280 guest=1280x720 rotation=90, CPU upload/readback=0, capture configured for PID24731. Host presenter open is not guest acceleration.

Validated HTTP observation 013 at 21:49:14.786169Z: 724986290 retired / 90108 calls / 811.771391722 s; accounting-fault=0, final=0, no terminal fault/raw/end. Original guest kernel reports both disk and GPU VirtIO-MMIO registrations (GPU 0xf0003000 IRQ9) and initramfs unpacking. Driver probe, guest prompt, readiness, Xorg, KDE and visible G03 guest frames still unconfirmed. Recorded CmaFree 515072 KiB unchanged. Observer PID117525 and receiver117121 alive at 21:49:44Z. HTTP identity validation is not atomic live-process attestation.

## Host controls
Adapted prior audited G02 host sender and capture wrapper to G03 PID/start/argv/runtime/launcher and new sample paths. G02 guest script paths, nonce 07bb8ffa632a4356a37262f90aea9920 and guest markers intentionally retained because the same initrd is immutable. Initial local string-replacement drafts left three stale shell-variable paths due to shell expansion; rejected by manual diff and never transferred or executed. Corrected reviewed LF scripts passed WSL sh -n, exact diff review and independent sender seals. Serial 0013 staged only these files in /run/p0/p1-stock-gpu-g03-01/guest-controls-01, physical BusyBox sh -n and receiver sizes/hashes passed:
- g03-send-once.sh 6205 B SHA256 90537e28e8acc5ac4f7202fd65f6b928e3ba6937559efd673c67562ce0113635, Git commit 04c660c68ecdf74dd1768615543ea6aab12db0c9.
- request_g03_capture_once.sh 5442 B SHA256 40fb14dfec032f2bd8067ce148ebbe05d0f80f74cc5d93b6dd05194176a02932, Git commit 7c0847f1bcd61999f6d2660547718d5edbe6e248.

No invocation of either wrapper yet. After actual guest prompt and both exact P1GPU markers, freshly validate ownership/FIFO and serial size/hash/host uptime, then dispatch readiness once. Actual completion marker and fresh prompt precede Xorg start, then actual ready status and client markers. Capture remains once-only, requiring fresh verified owner/handler, authenticated client marker and post-client resource frame; do not request prematurely or claim capture from a signal.

## Orientation: separate offline evidence
Read the exact native11 presenter source manifest (Exoboot source 88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3, tree de68f4ddf1d247732fe8788ccc8982fd61defae8). Geometry rotates clockwise with top-left logical origin; texture Y flag is handled separately. No production modification.

Rehashed archived G01 capture p0/p1-g01-prep-2645-01/capture-evidence-01/frame.ppm: 7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80, 720x1280 RGB, frame291/resource289, rotation90, composed back-buffer only. 918267 green pixels (0,170,0), 3317 white, 16 gray. White pixel bounds raw x625..717 y0..358. Tested all four dimension-swapping orientations by contiguous bright-pixel row bands; no OCR or image mutation. Inverse90 maps to four left-aligned text bands matching G01 marker line positions/order (row ranges 2..11,34..43,50..62,82..94; x ranges 0..230,0..302,0..54,0..358). Other three transforms place rows at bottom or right. Portable analysis script commit 059e4dda2e583b8b4f59dadaf707f993be04fd38; executed local version differed only by fixed input path.

This establishes G01 back-buffer layout consistent with the programmed 90-degree rotation, not physical panel orientation or a full glyph-level oracle. G02 panel photo is from a different run and G02 capture never completed. Do not select a speculative flip; need same-frame guest corner/axis marker, raw composed capture and panel photo to distinguish texture-origin vs final scanout. No G03 changes to rotation.

## Continuity
Laptop root Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0, G03 prep p1-g03-prep-12-01; observation-loop-01/latest.json. Last serial command 0013; 6657 bytes sent, 32143 received at 21:49:44Z. Old queue 0213 untouched. Existing G03 bounded read-only observer is active, no new automation. YodaBR memory ingest of prior G03 checkpoint timed out, subsequent search also timed out; no duplicate write attempted. Git evidence is authoritative. No SD/IPL/slot A/original Ubuntu writes or source rebuild.
