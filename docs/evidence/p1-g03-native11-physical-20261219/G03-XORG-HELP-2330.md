# Physical G03 original Ubuntu Xorg help passed

The guest kernel mounted ext4 vda read-only without the journal at
guest time 425.911538. The physical observation at 23:26:14 UTC
included the six original ELF digests. The SHA-256 values match the
separately extracted Ubuntu files.

| File | Bytes | SHA-256 |
|---|---:|---|
| /usr/lib/xorg/Xorg | 2535552 | f90b527b655f1cd38311e42360e3131d6b034ddac14129427063a9f1c1c6a705 |
| /usr/lib/xorg/modules/drivers/modesetting_drv.so | 123752 | 134469c79c4db6fac706906878f9ee6da3404cf3d4e3fc68bf9d25cb0a7ebde7 |
| /usr/lib/xorg/modules/libglamoregl.so | 221600 | 404127fbf1c686b60f8218177b873fba8d110b284c7d84fd8fed5e4a1e276f39 |
| /usr/bin/xmessage | 23744 | ca83b8076654a9022a76a598bdbb23d30f6a02963b62cddf051aefe5d4a11bc4 |
| /usr/bin/xdpyinfo | 39992 | 0d6934a0a06afe4dce863fc5f5990c4455ba8cfcb7f84359ce1c34777884a3b1 |
| /usr/bin/xauth | 56280 | ffcb5f569bf9fce94cbf37f5d61790d463508c6122511a5f4c6e280d3633086e |

## Execution

The guest ran the original /usr/lib/xorg/Xorg -help in the read-only
chroot on the same Native11 process. The guest timeout was 60 seconds.
The independent WSL AMD64 output matched the physical guest readback
byte for byte after serial CRLF normalization. Stdout was empty. Stderr
was 6,666 bytes with SHA-256
`0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
The guest separately reported that file digest.

```text
G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60
G02_GUEST_READINESS_COMPLETE nonce=07bb8ffa632a4356a37262f90aea9920 records=/run/p1-g02-original-xorg-01 server_started=false frame_claimed=false original_root_writable=false
G03_CARD_RC=0
skrillex-stock-gpu#
```

This followed the one original readiness invocation, [card refusal and
sealed continuation](G03-CARD-2254.md). The refusal remains in the log.
Run identity in the private proof-20261219T233023.608074Z matched before
and after reading the logs. The non-atomic sample contained 4,105,264,579
instructions in 510,194 calls and zero accounting faults. The runner
prefix had 3,649,465 bytes, SHA-256
`2c494eeede76c826cc5c289f8498f1d6aec181850a2e6f52b2427ace683b27ca`.
Command 0025 independently observed the same 68,635-byte serial prefix
on Switch with SHA-256
`ede0b9ccb46b941585cd6d4b7d82380965371c11143c127c1aa97bcea138e2f8`,
runner 24731, tick 16894479, expected argv, supervisor 24200 and only
the two expected FIFO descriptors. Producer and consumer were at 1469.

The [collector](collect_g03_capture.py) pins this prefix during recovered
capture collection and verifies both stream payloads before archive creation.
Set G03_HELP_PREFIX to the private 68,635-byte serial.log and provide the
[earlier test fixtures](G03-DRM-2305.md). All 64 tests passed including
truncation and single-byte corruption of the physical help text.
This establishes the usage path only. Server startup, display readiness,
a client frame, Plasma and guest acceleration need independent evidence.
