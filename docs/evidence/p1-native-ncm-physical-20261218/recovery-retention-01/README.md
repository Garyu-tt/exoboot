# Actual native NCM recovery and fresh retention

This packet preserves two completed physical operations on the original host
boot `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. It qualifies guarded gadget
restoration and enumeration/retention. IP traffic is evaluated separately.

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| `physical-recovery-retention.tgz` | 59,283 | `c55751e20d4328b0555efb19f3640ebf3e27c4fc0f64cf03d2dfdae00d4a87ab` |
| `windows-enumeration.json` | 6,496 | `4f3b67999dcb1beb4decd68b174be8d11adb2ada027b203bd8f2591ecafcb83b` |

The legacy failed attempt `usb-ncm-1db927ecd4bc492488e96a4a860c7ac5`
retains its old helper and snapshot manifest digest
`f9cea0601b5b4a2b5ee957c1497498362aeca2a0f96af8212747dd26feacd3ce`.
The newly sealed recovery checked that original seal, absent legacy worker and
guest runners, exact original gadget inventory, owned function/link and lock.
Its final `recovery-v1/result` is `verified-acm-only`, state `rolled-back`;
`gadget.before.tsv` equals `gadget.restored.tsv`. Only after verification was
the operation lock released. The original sealed helper was not overwritten.

A fresh attempt `usb-ncm-d5f8bdd5dd7943a8b7e65b6c1df7424e` used helper
SHA256 `62e59a14422efbbd8363968dfca4a9091d60121976359ebe5bbf4a78be56898b`.
It reached `retained` after the actual console `/dev/ttyGS0` returned challenge
`9401597c13a84e3eab5475630e1d9455` and the saved Windows receipt matched.
Original before/check/added inventories remain identical. ConfigFS supplied
literal link `../../../../usb_gadget/exoboot-p0/functions/ncm.p1`, captured
with device/inode `15:36184`; the helper validated both canonical ownership
and the recorded literal/identity.

The independently saved
[verification](../usbipd-review/ncm-physical-verification.json) covers all
34 entries in the original/fresh snapshot and recovery manifests, unchanged
inventories, final states, confirmation TTY/nonce and Windows receipt digest.
These are checks of actual exported files, not a second hardware execution by
the reviewer. `raw/` contains the exact regular files extracted from the archive.

Subsequent direct Windows UsbNcm ARP/ping failed with `Wrong NDP SIGN`, despite
successful enumeration. See [the transport continuation](../usbipd-attempts-01-02/)
and [retained USBIP alternative](../usbipd-attempt-03/). No native kernel,
Windows driver, guest image, boot slot or SD content was replaced for these
transport operations. Guest Linux/KDE and acceleration remain separate goals.
