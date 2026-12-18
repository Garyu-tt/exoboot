# Retained standard Linux NCM transport through USBIP

**Actual result: retained**, 2026-12-18 15:15:57.497 UTC (17:15:57 Kyiv).
This accepts a host delivery channel and a sole live serial console on the
unchanged physical Switch boot. It does not accept a guest launch, guest
network, KDE, display output, accelerated rendering or sustained throughput.

| Identity | Value |
| --- | --- |
| Physical device | `USB\VID_0955&PID_7020\NXV-2889FE3E-2FFA0E` |
| Original host boot | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Attempt nonce | `711267fac0fe43958a09317ec03d96b6` |
| Proven USBIP GUID | `813efda7-1d4f-4553-be2f-cebc95024105` |
| Acceptance receipt SHA256 | `7f0f43dfdb790fad8c74ce3ff67e26ac697ba651bb360cf7e32e4877004027bf` |
| Frozen serial proof | 1,311 bytes; `372502373541f3887b61b5e4c8dcd78a45fb61e0d37e90a9d510eeea2a102de5` |
| Network artifact | 59,283 bytes; `c55751e20d4328b0555efb19f3640ebf3e27c4fc0f64cf03d2dfdae00d4a87ab` |
| Current console at acceptance | WSL foreground session11, Windows PID12000, `/dev/ttyACM0` |
| Direct transport addresses | WSL `enx023112180001` 172.31.0.1/24; Switch usb0 172.31.0.2/24 |

The root coordinator used the same independently reviewed guard and unified
capture, with a fresh attempt, source session09 and separately named recovery10.
Session09 closed; both bind and attach returned 0. Existing standard WSL Linux
`cdc_ncm`/`cdc_acm` handle the same gadget without changing the native 4.9 kernel
or Windows drivers. Recovery10 was not needed or created.

The immutable serial proof directly contains the exact challenge followed by
the original boot ID and Switch-to-WSL three-packet ping with 0% loss. The
coordinator also observed the opposite three-packet ping. A bounded native
HTTP endpoint delivered the exact archive to the WSL side, after which the
strict Python publisher checked the fresh capture state, actual challenge,
explicit byte count and expected SHA. The receipt and final retain request
were published atomically without clobbering another attempt's files.

The guard reread the receipt digest, physical identity/nonce, owned GUID,
attachment and all other USB identities, and rechecked its monotonic deadline
before marking `retained`. The final saved state repeats the same acceptance
SHA. The five non-target USB identities remain unchanged. `commands.jsonl`
contains one successful bind and one successful attach, and no unbind for
this retained attempt.

`raw/` preserves all immutable guard evidence except the duplicate network
payload. `artifact-hashes.json` pins that payload to the independently matching
[existing native recovery archive](../recovery-retention-01/physical-recovery-retention.tgz).
It records 13 artifact identities, including the zero-byte driver log. The
reviewer read saved files only; active serial11 was not recopied while the
coordinator prepared S31 delivery.

The [independent local verifier](../usbipd-review/verify_saved_evidence.py)
checks the complete receipt chain, owner identity, saved serial proof, hash
manifests and retained state, alongside both prior failures and recoveries.
The WSL-to-Switch ping terminal stdout is not contained in this guard packet;
its success is explicitly an operator observation. The input transfer and
S31 launch need their own subsequent receipts.

Current ownership is recorded for continuity, not for unverified PID reuse.
Only the coordinator may stop or replace the active console, release the
retained transport or issue guest launch commands. The accepted S27 bundle,
boot slot A, common IPL, SD and original guest inputs remain the rollback baseline.
