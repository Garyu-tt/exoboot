# R46 - MEAPI delta snapshot transport

Native development only. MS_CAPTURE_DELTA (0x104) takes the last completely decoded frame ID; replies provide payload size and new frame ID. Raw frames retain the exact framebuffer size, KEY1 carries the existing LZ4 block stream, and DLT1 carries the count and ordered indices of changed 4096-byte blocks followed by raw block data. A missing/mismatched base ID or dense change falls back to a full keyframe. Host advances its base only after a complete validated download. New USB generation and teardown clear the device base. R37 raw and R38-R45 LZ4 capture remain supported.

Synthetic unchanged frame: 8 payload bytes; two changed blocks: 8208 bytes; raw frame: 3686400 bytes. These are payload sizes, not USB wire traffic or measured FPS. Peak additional working buffers are roughly 11.1 MB including the existing snapshot; capture/comparison are synchronous. No guest OS support, watchdog, hardware deployment, or real frame rate measurements in this revision. Existing R37 activation blocker remains. Safe profile stays at R44.

Validation: delta C codec, screenshot dispatcher and 7373 raw chunks, 200 simulated link sessions, 22 Python tests, 20 route tests, full ARM build. Initial ARM callback type mismatch fixed; existing compiler warnings remain. Native Nyx 522853 bytes.
