# One-shot guest acceptance sender v2

This separate helper preserves v1. Both versions use `sample-N/acceptance-once`, so a reserved attempt cannot be retried through either version.

Invoke only after the actual guest prompt has been observed in that sample's UART. Supply the explicit sample path, runtime path and SHA256, a fresh 32-character hexadecimal nonce, and the byte count of the observed prefix ending in `skrillex-p0# `. V2 retains that exact prefix in `before.serial`, with its SHA256 in `delivery.json`.

Kernel messages may append after the observed prompt while the interactive shell is still waiting. V2 permits those messages while requiring the UART size to remain between the observed byte count and 16 MiB. Inside the timed child, after checking the live runner and opening the FIFO, it snapshots the entire current UART prefix in `prewrite.serial`, verifies its length and original prompt prefix, checks that the live log still begins with that complete snapshot, and records the snapshot size and SHA256. The full prewrite snapshot must not already contain the nonce. Additional append-only UART output is permitted; no current trailing-prompt requirement is imposed.

The PID/starttime, actual executable and digest, FIFO inode, stdout serial inode, raw-status absence, boot identity and `--serial-stdin` checks remain. FIFO opening and the single command write occur inside a three-second timeout with one-second termination grace. The saved receipt identifies delivery only. The original observer continues to inspect new bytes after `before.serial`; echoed input cannot satisfy its anchored nonce, standalone `x86_64`, expected kernel release, arithmetic and subsequent-prompt block.

The local synthetic suite passed 13 transport cases. It includes a kernel message already present and one appended immediately before the timed child; both are retained in the prewrite snapshot. Wrong runtime digest, missing prompt, completed process, reused nonce, nonce in the intervening tail, truncation, size overflow, changed prefix, replaced serial inode and blocked FIFO are refused. Both versions reject a repeated attempt. All prior response-parser rejection cases remain covered.

Independent review by `sse_continuation` approved the exact sender hash. These files neither operate the Switch nor claim guest acknowledgement or physical display evidence. The target BusyBox host check and any actual delivery have separate receipts.
