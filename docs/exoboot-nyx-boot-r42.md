# R42 - opt-in tracked Nyx boot

A local, explicitly provisioned 32-byte SHA256 manifest at exoboot/nyx-boot.sha256 binds the active image. Absence preserves legacy boot with no journal writes. A malformed manifest or a digest mismatch rejects the active image. Backups retain R41 structural validation; their hashes are not trusted or stored by this revision.

Two alternating 52-byte journal records (nyx-boot.0/.1) hold sequence, pending, failures, image digest and a non-cryptographic corruption checksum. Before a tracked boot the IPL writes/syncs/readbacks the next record. A pending attempt counts as unsuccessful on the next boot; two consecutive unconfirmed attempts skip the active image. A different manifest/image digest resets the failure counter while preserving sequence. Equal sequence or unusable journal fails closed. A copy of the pending record is passed through existing reserved IPL/Nyx RAM. Nyx confirms after display initialization and 2 seconds of GUI-loop operation; only the exact current pending record can be confirmed. Confirmation is local, not proof of USB or guest health. No autonomous hardware watchdog or reboot is added; fallback occurs on the next boot. Abrupt shutdown before confirmation counts as failure. A failed journal write can cause conservative fallback; power-loss atomicity on FAT32 is not guaranteed.

The offline manifest generator creates a new file exclusively; it cannot verify handshake support in arbitrary older images. Provisioning must be limited to matching R42 IPL/Nyx after hardware qualification. R42 rejects MEAPI activation when a manifest exists (ACT_BOOT_TRACKED) to avoid a stale manifest; coordinated manifest replacement is not implemented. Neither stock Nyx nor the running console is modified during this development run.

Validation: 14 state-machine assertions; R41 selector and R40 transaction regressions; 20 route tests and 15 Python tests. Full ARM build and final Nyx rebuild succeeded with pre-existing warnings. R41 artifacts saved before build. Physical FAT fault injection and boot acceptance not performed.

hekate.bin: 108760 bytes; SHA256 e763668545e82f27cede21ded6952f4aa8a11cb6e2e61f7cb2063e84152ee657.

nyx.bin: 521253 bytes; SHA256 17a2441aa986228287ff3e1cf15aaa426ad55935129c632f0146754efd2298ff.
