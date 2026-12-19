# G01 guest image — captured content verified, panel observation pending

## Outcome and scope

G01 produced a genuine x86 Linux guest framebuffer image on the physical Switch native output path. Root's visual review confirmed the exact white guest banner and nonce `35d32ade3c254a2f29d608ff6499a0e7` on the green phase-A field. The original captured frame is **291**, guest resource **2**, producer **291**, consumer **291**, resource-frame counter **289**, cause **flush**.

**physical_panel_observed=false; photo_available=false.** This checkpoint establishes captured guest content, not optical acceptance of the Switch panel. It does not qualify a full Ubuntu desktop, KDE, guest 3D acceleration or performance.

![Exact original G01 captured image; native orientation preserved](Switch-G01-Guest-Framebuffer-20261219.png)

The PNG is a pixel-preserving representation of the original PPM, with native 720×1280 orientation retained. Metadata records rotation90 and guest crop1280×720. No image was generated, redrawn, rotated or edited while preparing this checkpoint.

## Preserved evidence

- `capture-evidence.tgz`: **223680 bytes**, SHA256 `3d848a515c64e87656cd2ab0724c555c9b237b410d84256dea269ccae057db45`. Exact existing archive, verified on laptop/local before this checkpoint, then copied byte-identically here.
- The archive's **15 regular members** include the original 2,764,816-byte `frame.ppm`, 601-byte metadata, complete exported runner/serial prefixes, memory samples, HTTP retrieval records and saved identity fields.
- Original PPM SHA256: `7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80`.
- Original PNG: **8657 bytes**, SHA256 `7eea5a521e18e7008d97cbcee0855dfcaa198cde8b23695b387089a1767d2eb0`.
- `capture-integrity.json` records format/hash/pixel checks; it deliberately makes no visual guest-content or live-owner claim. `root-visual-review.json` separately confirms the actual nonce/banner image. Both original receipts are retained unchanged.
- `physical/` contains the relevant raw 0172–0182 responses, plus0161/0167 staging receipts that bind the guest payload and control-script hashes. 0176 confirms the sole guarded SIGUSR2 request with status0; 0177 records the completed frame; 0178 records original capture-file hashes; 0179 retains the real guest marker ACK and original prompt.

The capture was requested once after frame 290. The next natural guest resource flush completed frame 291. **No refresh payload was sent.** The capture metadata has `capture_uploaded_pixels=false`. The prepared but unused refresh payload is preserved only as source/control evidence and marked unexecuted in `source-controls.json`.

`requests.json` inside the archive records HTTP retrieval, not the signal request. The actual target `capture-request-01/request.txt` and `signal-status.txt` are not copied into this checkpoint; command0176's original response and the single raw capture-request line are retained. No substitute target receipt was manufactured.

## Same run and original inputs

The run is PID1944/start14991244, started2026-12-19T16:18:16Z, host boot6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6. Live /proc records in0172/0175/0179 bind that identity around the operations. The copied download before/after files are saved launch identities, not fresh live /proc observations; download.json retains that limitation.

The runtime is unchanged **native09**:602544 bytes, SHA256 `fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b`. The canonical Skrillex source is df4adc4b074d9fbe96ec29cff298e11bec175c58/treec96942e46fef49eeeed87a64275fe843457df393. Exact builder, manifest, presenter, kernel, module, initramfs and control-script seals are in `source-controls.json`.

G01 uses the original Ubuntu6.8.0-151-generic kernel and signed original virtio_gpu/virtio_dma_buf modules with the existing S30 diagnostic initramfs and original Alpine userspace (actual release output3.25.1). It is not the full Ubuntu desktop root filesystem. Guest console parameters include tty0 plus ttyS0 and fbcon=nodefer; no kernel/distro source patch was introduced for G01.

## Work outside this checkpoint

The raw capture archive is an active-run evidence snapshot, with log_snapshot_atomic=false. **The complete closed/final G01 archive is still pending.** These files must not be presented as final-run completion records.

0180 records successful delivery of the nested text-shell start. 0181 confirms its actual new `G01-VT-SERIAL#` prompt and the same live PID/starttime. 0182 records the once-delivered 59-byte probe. The actual HTTP observation at 2026-12-19T17:37:36.138987Z contains:

```text
Linux 6.8.0-151-generic x86_64
uid=0(root) gid=0(root)
/dev/ttyS0
G01-VT-SERIAL#
```

These are actual command results with a new child prompt, preserved in `physical/g01-text-probe-http-173736.json`. It records a 57719-byte serial length/hash and the returned tail; the new complete serial bytes are not included in the earlier capture archive. The shell routes guest serial input through original BusyBox and tees output to guest tty1 plus serial. **Exit has not been sent**; return to the original parent shell remains pending. This does not establish keyboard/virtio-input operation or optical panel output. Captured frame 291 predates the text probe and shows the phase-A marker, not the uname/id/tty results.

The separate `/workspace/scratch/2645b378ad15/G01-progress-report.ru.md` is the substantive Russian progress artifact with an absolute local image link for chat delivery; it is not copied into this Git checkpoint. This handoff uses relative image links for Git review. Preparation used only local copies, reads and source/record hashes. This local preparation performed no hardware/laptop call, image edit, runtime change, Git operation, GitHub write or root worktree edit. Root owns publication. `checkpoint.json` and `SHA256SUMS` bind the files.
