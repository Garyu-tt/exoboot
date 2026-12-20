# G07 physical VirtIO GPU driver and the first guest prompt

On 20 December 2026 the [Native15 diagnostic](G07-START-1102.md)
reached the original Ubuntu x86-64 kernel's VirtIO GPU driver on
the same physical Switch Lite. The [prefix reader](G07-PROOFS.md)
accepted the first prompt **before** guest input. No Xorg, visible
application, panel transform or guest acceleration is inferred here.

## Guest kernel clock

The first occurrence in the serial stream was used for each event.
The diagnostic prints the kernel log again later in the same boot.

| Guest seconds | Observation |
| ---: | --- |
| 72.069228 and 72.122914 | MMIO block and graphics regions registered on IRQ 5 and IRQ 9 |
| 151.873077 | Watchdog soft lockup for 26 seconds in effective_prot during the kernel page table walk |
| 172.015224 | First W+X check passed |
| 199.873135 | Watchdog soft lockup for 26 seconds in note_page during the user page table walk |
| 206.014384 | Second W+X check passed |
| 206.026824 | Kernel launched /init |
| 215.837433 and 215.843611 | VirGL IDs 1 and 2, maximum versions 1 and 2, limits 308 and 1,408 bytes |
| 215.904884 | DRM initialized virtio_gpu on virtio-mmio.1 minor 0 |
| 217.919819 | Console changed to a 160 by 45 colour framebuffer |
| 219.584918 | fb0 reported virtio_gpudrmfb |

Both module hashes matched. The DMA-BUF and GPU insertions returned
zero. The diagnostic confirmed binding, card0 and renderD128.
The first mode on the connected card0-Virtual-1 output was 1280 by
720. The unchanged G02 driver fixture reported DRIVER-PASS and END
before the first diagnostic prompt.

## First verified prompt

The 11:54:39.495151 UTC snapshot passed 273 paired samples through
2,185,026,280 retired instructions and 271,698 calls. There were
968,865,493 lookups, 479,351,145 prefix hits, 217,590,682 full hits
and 271,923,666 misses. The last presenter row in this snapshot had
producer and consumer 49, resource 2, 47 resource frames, two clears,
zero cursor frames and zero readbacks. The independently read files
do not represent an atomic frame sample.

| Private input | SHA-256 |
| --- | --- |
| Snapshot | `d2f30a96f72f052235abf7145990d1647dd4560a634ab042651a87a9987e6241` |
| 54,698-byte guest log | `22ca3afcb2705dd9647ef1d391aceabc870411f0442b74a158d6b125ac622c15` |
| 1,264,448-byte runner log | `6aa0d2410849d619c023c5a7a666ddd4fbbcdeff2c97feb6dcb48e00fee68e27` |

Command 0097 checked the unchanged argument vector, boot ID, runner
32224, start tick 21733743 and parent 31336. The log still matched in
size and digest. The empty FIFO had only the supervisor's fd 8 and
the runner's fd 0. No earlier delivery existed. A later host sample
had producer and consumer 79 and 77 resource frames.

The one-shot sender accepted **0098** for readiness at 11:55:06 UTC
on the receiver clock, reporting status zero and stable process
identity. Delivery does not establish a successful guest operation.
No capture request or client input was issued at this point.
