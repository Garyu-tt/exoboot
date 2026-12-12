# R36 - authenticated preboot management bridge

Adds owner-provisioned USB administration without per-command on-screen
confirmation. The host key is 32 bytes, stored in a local host file and
exoboot/meapi-admin.key on the SD. No key means no privileged operations.
The security engine produces a fresh 32-byte challenge per generation;
each privileged request carries HMAC-SHA256 over challenge, generation,
sequence and exact body. It is not encryption and does not protect against
a malicious host with access to the key or physical access to the SD.
No arbitrary file path, arbitrary execution, or NAND write command.

Host: tools/exoboot/meapi_admin.py --vid 0x1209 --pid 0x0001
--key <host-key-file> <command>. Commands: probe, stage <nyx.bin>,
activate <sha256>, reload, reboot, poweroff, click <x> <y>, abort.
Stage verifies size, Nyx magic, SHA256 and readback, publishes a new
candidate only, and never overwrites an existing candidate. Activate
rechecks the digest, renames the old custom Nyx to a numbered fallback
and promotes the candidate; if promotion fails it attempts restoration.
Reload is separate and runs only after its response transfer completes.
FAT32 rename sequence is not power-loss atomic; if power is lost between
renames the existing loader has no automatic backup selection. Do not
update when power is unstable. This does not replace payload.bin or
stock Nyx. A failed .part/candidate may require cleanup on SD.
The remote pointer sends a bounded 100 ms click via a dedicated LVGL
input driver. Local touch/button activity cancels remote pointer.
No guest-controller injection or remote power-on from full shutdown.
The existing physical volume-button cancellation remains.

Validation: ARM firmware built; C/Python HMAC interoperability with
OpenSSL, tag/body tampering, generation/sequence replay, bounds;
mock host staging; 200 link sessions; broker 198005 checks; full
synthetic screenshot transfer; UI route/geometry tests. Physical
authenticated commands, power and update/activation remain untested.
Prior R35 physical screenshot succeeded in 180s (3.6864 MB).
