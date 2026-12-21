# G01 physical panel confirmation — 2026-12-19

The owner reported in the active development conversation:

> На экране появились строки Linux на зелёном фоне но сейчас чёрный экран

This confirms that Linux text on a green background was visible on the actual Switch LCD, independently of the already preserved framebuffer capture and producer/consumer counters at checkpoint `5367b511f963c547c9febd0818eb35d8ba51c94b`. The captured guest marker was `35d32ade3c254a2f29d608ff6499a0e7`; resource 2, frame 291, producer/consumer 291/291. The owner did not supply a photograph or independently transcribe the nonce, so the visual observation is not a separate pixel-exact photographic attestation.

G01 was intentionally terminated at 17:52:34 UTC (raw status 143), with all recorded owners absent and a verified final archive (833731 bytes, SHA256 `9112b556d9d08d084df8a23f0417420e481f55ec3f29ae35a11654a7dbc4f508`). The later black screen is consistent with that termination, not an observed new GPU fault.

Fresh serial read after reconnect confirms native10 standalone physical controls `numeric`, `off`, `on` all passed; `NATIVE10_PHYSICAL_BATCH_STATUS=0`. This is not a full native10 guest boot qualification.

Next gate: original Ubuntu Xorg using the stock read-only root image and native VirtIO GPU driver. No KDE or accelerated 3D claim is made. Preserve slot A, common IPL, SD and original guest image. No host-generated substitute frame is acceptable.
