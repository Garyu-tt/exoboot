# Physical NCM enumeration and guard failure — 18 December 2026

This file preserves the initial failed transaction below. Subsequent outcomes
are separate immutable packets:

- [Legacy recovery and fresh native NCM retention](recovery-retention-01/):
  actual ACM-only restoration, original seal/inventory checks, then a fresh
  serial challenge and Windows enumeration receipt.
- [USBIP attempts01/02](usbipd-attempts-01-02/): the direct Windows data path
  failed; the first alternate attachment failed a WSL lifetime precondition;
  the second carried real traffic but rejected an empty acceptance receipt.
  Both scoped USBIP attempts restored the original Windows USB/ACM state.
- [Retained USBIP attempt03](usbipd-attempt-03/): actual host serial challenge,
  matching network bytes and final owned-GUID/inventory acceptance.
- [Independent review and verification](usbipd-review/): reviewed source
  snapshots, offline controls and reproducible checks of the exported raw files.

## Original failed transaction

This is actual Switch/Windows evidence. It is not a successful completed NCM
transaction or data transfer.

The helper SHA256 was
`c92702945feedde7967b80dd49d3fa28c97e716848afe980689df0b71ac49a36`;
its sealed attempt is `usb-ncm-1db927ecd4bc492488e96a4a860c7ac5`, manifest
SHA256 `f9cea0601b5b4a2b5ee957c1497498362aeca2a0f96af8212747dd26feacd3ce`.
It ran on the unchanged accepted host boot. The original serial owner exited
after re-enumeration; the same capture implementation reacquired COM3 as the
only owner, session `04-ncm-proshka`, PID 19444. A real host command returned
the expected boot ID and ConfigFS state.

## Observed result

Windows reported both ACM (`usbser`, MI_00) and `UsbNcm` (MI_02) under the same
physical composite parent. Both PnP problem codes were zero. Network adapter
ifIndex 79 has the requested MAC `02-31-12-18-00-01`; its link was down because
no host network configuration had been performed. The saved JSON receipt is
6766 bytes, SHA256
`dbfc03b302f34b7e7f8d7ec632c5b4725eb81f6d0981721f796278d60db536a2`.
Its optional live-log hash is null because PowerShell could not open the
capture's shared file; that failed ancillary read is not represented as a
verified log hash. The archive and serial excerpts are separately preserved.

The guard then rejected its own NCM link. ConfigFS synthesized the literal
`../../../../usb_gadget/exoboot-p0/functions/ncm.p1`, although creation used an
absolute target. `readlink -f` resolves exactly to the intended NCM function.
The directory remains `15:23552`, matching the guard's recorded ownership;
the link is `15:26633`. Original gadget inventory comparison reports no change.

The faulty absolute-literal comparison was present in both candidate and
rollback validation. Consequently state became `rollback-failed` before a
confirmation challenge was created. UDC remained bound/configured and ACM
remained usable. No confirmation, retention, routing, throughput or guest
networking claim is made. The original operation lock and sealed helper were
left in place while an explicit checked recovery path was developed.

## Preservation

`failed-guard-01.tgz` is the complete original attempt exported through the
recovered serial owner: 10243 bytes, SHA256
`6283a08e4d7e068538af17f07dbfaf4157a45873a017ac9b779a5f626eb54227`.
The received bytes were reassembled and checked against the device hash before
extracting regular files under `failed-guard-01/`. Original state, worker
identity, snapshot manifest and old helper remain unchanged in that archive.

The fix must verify canonical target plus captured literal/link identity for
new transactions. Recovery of this legacy attempt must independently check its
seal, absent worker and guests, unchanged original gadget, owned function/link,
MACs/interface, binding and lock, then restore and verify ACM-only before
unlocking. It must not rewrite the old sealed helper or remove its lock as a
shortcut. Record the subsequent actual recovery in a separate evidence entry.
