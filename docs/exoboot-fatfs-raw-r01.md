# RAW adapter R01 (#10)

Existing FatFs FIL -> Exoboot block device. Requires an already opened,
exclusively owned file and explicit writable opt-in. Rejects invalid sizes,
unexpected file size changes, range violations, seek mismatch and short I/O.
ISO geometry 2048 is read-only. No file creation, destructive operations,
physical disk access, automatic mount or conversion. A write error can
partially modify the image; no crash atomicity guarantee.

CI uses the actual FatFs headers and mock I/O on a host, plus ARM compilation.
Neither validates real SD transfers, cache/DMA alignment or durability.
Next: controlled SD integration with caller-owned file lifecycle, correct
alignment/bounce buffers, a disposable test image, flush verification and
read-only ISO mount. Segmented images and QCOW2/VHDX are separate tasks.
