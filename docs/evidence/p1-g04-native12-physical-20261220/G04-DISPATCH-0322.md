# G04 physical Xorg supervisor dispatch on 2026-12-20 UTC

**The original server launch was dispatched once.** The guest reported
`ready=false frame_claimed=false`. At this boundary there is no displayfd
result, X client, observed Xorg image or guest renderer result.

The single receiver continued from the [original Xorg help
result](G04-READINESS-0242.md) on the same Switch boot and Native12
process. Each input followed a separate current owner and prompt inspection.
The sender checked the launcher and binary, guest prefix, boot and process
identity and made a fresh delivery reservation. The operator verified
the expected runner and supervisor handles on the single input FIFO.
No G03 retry or change to the original initramfs or Ubuntu base was involved.

| Time | Host records | Observation |
|---|---|---|
| 02:43:10 | 0052 and 0053 | One setup delivery after the 66492-byte prompt |
| 02:46:31 | Guest | Exact 795-byte echo, G04_XORG_SEALED and new prompt |
| 02:46:55 | 0054 and 0055 | One start delivery after the 67359-byte prompt |
| 02:49:23 | Guest | Exact 650-byte echo only, 68034 bytes in total |
| 02:50:43 | Guest | Six successful entries from both manifests in order |
| 03:22:16 | Observer | First complete G02_XORG_START_DISPATCHED record |
| 03:22:27 | Guest snapshot | Exact dispatch record and fresh prompt |

The observer samples at one-minute intervals. Times are observations of
prefixes and do not determine the instant a process began executing.
The sealed RAM-only Xorg diagnostic has SHA-256
`804d38f60be37c09ce6ca4c922f4b2e7327795133bacfed56d85f8045309d294`.
The original Ubuntu binaries were left in their existing read-only mount.

## Private evidence

All three logs of 44 successive observations through the dispatch matched
prefixes of the final respective log. The 587 complete statistics samples
ended at 4698329371 instructions, 581996 calls, 8031527318863 elapsed
nanoseconds and zero accounting faults. The 1507 presenter records had
matching producer and consumer counters, including two clears and 1505
resource frames. Console updates alone can generate these records.

| Record | Bytes where relevant | SHA-256 |
|---|---:|---|
| Setup prompt serial.log | 67359 | e46ee574fd2a696e0449ce9391723ccbffc67cd5eca9716713f7997eb07d18c8 |
| Start echo serial.log | 68034 | eb75751d8ac989b0588cb9dea4dbb8523b284ce65ad82f56a05511f76046bd2a |
| Manifests serial.log | 68196 | d219394dd3bcff5be06ddc1b522edb18670eb43e64cc06238abbc029d8561bd4 |
| Dispatch serial.log | 68375 | 9f24bfab911dbb1ad8ea203c07aba16631d1aca5bb6e8271f632d10e9a48bdf7 |
| Dispatch runner.log | 3637031 | 219061a2dff56fcb6c30fc29d8f37972f667805f312e41b417e8223da570a5f6 |
| Dispatch snapshot.json | | f1617e0a4a38d12a5b0695aae70800310966f836472d02df6c94f078fd611ea1 |

## Offline checks

With the private observer directory as OBS and the same test inputs as
the sender and readiness suites, run the following in this directory.

```sh
export G04_SEAL_SNAPSHOT="$OBS/proof-20261220T025043.217423Z"
export G04_DISPATCH_SNAPSHOT="$OBS/proof-20261220T032227.812045Z"
python3 -B verify_g04_xorg.py "$G04_SEAL_SNAPSHOT" manifests
python3 -B verify_g04_xorg.py "$G04_DISPATCH_SNAPSHOT" dispatch
python3 -B -m unittest test_g04_xorg test_g04_readiness test_g04_sender
python3 -B -O -m unittest test_g04_xorg test_g04_readiness test_g04_sender
```

All 19 checks passed in each mode with the private inputs. Poll suffixes
in this test set are synthetic. The pending and ready checks require
a complete echo, a separate response and another prompt. A number alone
can be an exit status. Only a separate, exact ready marker after a valid
display number is accepted. Even that marker requires subsequent owner,
VT and authenticated client checks. These offline tests send no input.
