# Two scoped USBIP attempts with actual USB/ACM restoration

These are real physical Switch/Windows observations, exported afterward by
read-only file operations. Failed attempts are preserved without repair or
reuse. All USB, COM, WSL and network operations belonged to the root coordinator;
the reviewer only read saved files and checked their bytes locally.

## Native Windows data path before USBIP

The closed `raw/serial-06-ncm-final/received.bin` records the successful native
NCM retention followed by direct IPv4 diagnosis. Switch usb0 had 172.31.0.2/24;
Windows used 172.31.0.1/24 on the existing UsbNcm adapter. Serial output shows
zero received packets, a failed two-packet ping and repeated
`configfs-gadget gadget: Wrong NDP SIGN` on kernel 4.9.140-l4t. Enumeration
and MAC/link reporting did not imply successful packet exchange.

The [2019 upstream patch](https://lkml.iu.edu/1904.2/00652.html) describes an
NCM packet-signature initialization/format bug when a host uses NTB32 or relies
on the default CRC setting. That is a supported explanation of the observed
symptom, not proof from a USB control-transfer trace. No live native kernel
patch or Windows driver replacement was made. Existing standard Linux
`cdc_ncm` via scoped USBIP was tried as an alternate host protocol path.

## Attempt01: WSL lifetime precondition failed

Plan nonce: `c40ff93aee6142d09e1d961dd49a4550`.
The sole Windows serial owner, session06, closed before the reviewed supervisor
bound exactly `USB\VID_0955&PID_7020\NXV-2889FE3E-2FFA0E`, bus1-3.
`bind --force` returned 0; `attach --wsl Ubuntu` returned 1 because the selected
distribution had stopped after short commands completed. This was not an NCM
packet/protocol failure. The supervisor then unbound only its proven GUID
`6b3ab39d-4acb-41b1-9243-eb2b1de869e6`, restored the exact original USB identity
inventory, and automatically started session08, PID4660, COM3.

The actual saved response contains its fresh restoration marker and unchanged
host boot `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`; the response SHA matches
`acm-restored.json`. Final state is `restored`, 15:06:25.929 UTC. The next
attempt used an independently bounded foreground WSL keepalive.

## Attempt02: traffic passed, acceptance publication failed

Plan nonce: `0cc2c3c63f2246af8912e28cbdd532d5`.
Bind and attach both returned 0; owned GUID is
`e83a073e-ac23-4910-b71d-33a2358fe7de`. Standard WSL `cdc_ncm` exposed
`enx023112180001`, MAC `02:31:12:18:00:01`, direct address 172.31.0.1/24.
Foreground WSL capture07, Windows PID6944, owned `/dev/ttyACM0`.

The coordinator observed 3/3 replies in both directions. The saved serial07
bytes directly contain the nonce/boot response and Switch-to-WSL 3/3 replies,
0% loss. A bounded native HTTP server sent the 59,283-byte archive to WSL;
the independently read network file is SHA256
`c55751e20d4328b0555efb19f3640ebf3e27c4fc0f64cf03d2dfdae00d4a87ab`.
The WSL-to-Switch terminal ping output is an operator observation; it is not
present in the immutable guard command log, which records usbipd calls only.

The PowerShell publisher then encountered a sharing violation reading the
active capture. Its nonterminating errors created a **zero-byte**
`acceptance.json`, with the empty-file digest
`e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`.
The guard refused JSON decoding and did not retain the device. It unbound
only its owned GUID, restored all original USB identities and started
session09, PID15844, COM3. The captured restoration response again proves the
exact nonce and unchanged host boot. Final state is `restored`,
15:12:06.031 UTC. The empty acceptance and original retain request remain
unchanged here; successful traffic does not convert this into a retained trial.

## Evidence and repeatable readback

`raw/` preserves all files of both attempt directories, plus the closed
serial06/08/07/09 captures and command receipts. The serial06 RX file was read
in bounded chunks, each tied to the same full length/digest. The already saved
network archive was reused locally only after its complete laptop byte count
and SHA matched; it was not synthesized from an expected value.

The `*-hashes.json` manifests pin every exported file. Run the entirely local
verifier from the repository root:

```sh
python3 -B docs/evidence/p1-native-ncm-physical-20261218/usbipd-review/verify_saved_evidence.py
```

It checks all 93 stored artifact identities across these packets and attempt03,
exactly one bind/attach/unbind for each failed attempt, owned GUIDs, restoration
and unchanged other USB devices, actual serial proofs, and the final accepted
receipt chain. It does not open a device, start a process or use the network.
The new strict Python receipt publisher and its 25 controls are preserved in
[acceptance review](../usbipd-review/acceptance/). The successful fresh operation
is [attempt03](../usbipd-attempt-03/), not a repaired retry of attempt02.
