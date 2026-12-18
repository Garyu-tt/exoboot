# Verified stock Ubuntu desktop delivery

The original 3 GiB stock desktop image, its original Ubuntu kernel and stock-generated initramfs are now in the new Windows Documents project directory identified by `handoff.json`. This is input preparation only; no physical boot or acceleration acceptance is asserted.

`vm/` preserves preparation and direct pinned SFTP records. `windows/` preserves byte-exact receiver receipts, stdout/stderr, the sealed source manifest and source scripts. `vm/source-identity-final-exact.json` preserves integer identities without JavaScript number conversion; use it with the original sealed manifest for exact identity review. The earlier `vm/snapshot.json` is a convenience summary and is not the authoritative large-integer identity record.

The first receiver stopped before decompression on a real Windows path/fd ctime semantic difference. Version2 uses volume/file ID, mode, size, mtime and explicit birthtime, verifies the same original archive/manifest, bounds expansion at 3,221,225,472 bytes, hashes the stream, rereads the actual written file, and performs no-overwrite atomic renames. All first-attempt files and errors remain. No image or manifest was regenerated to pass this gate.

Final result: `windows/receiver-v2-result.json`; completed bounded supervisor: `windows/receiver-v2-supervisor-result.json`. Both passed, and no .partial files remained. Keep the delivered ext4 as a pristine control input and use an independently identified copy for future writable guest boots. Physical placement and boot remain a separate operator action.
