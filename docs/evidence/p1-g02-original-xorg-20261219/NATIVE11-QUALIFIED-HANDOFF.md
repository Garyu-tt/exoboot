# Native11 build and package qualification — completed

At 20:43:29 UTC on 2026-12-19 (22:43:29 Kyiv), the one native11 build finished with status 0. WSL supervisor PID 93587 is absent. All 147 named baseline command outcomes match native10 exactly, including 37 expected nonzero negative controls. All 294 raw stdout/stderr hashes verified. Full-profile additional MOVD/MOVQ controls passed: USIR 8598 cases, native AArch64 under QEMU 8598 cases, 96 real AMD64 store cases, existing 378 native move cases and 12 hardware fault cases.

Skrillex source eb8e343d44fd297e2dee77eefabb5450288d1913, tree c55520da489697983255c5db4d6cdce1b2e32bf4. Existing five CI workflows successful. Separate package audit passed at 20:55:47 UTC; raw result committed as 1bedb59ce7d4a026a80010eacc1200b1286f253d; JSON SHA256 eb6e51759c09f529dc492222c68d500e9f632e8a6e319acd59c4c59ed13d5f38.

Laptop directory: Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-native11-20261219-01. No further build needed for this package.

| Artifact | Bytes | SHA256 |
|---|---:|---|
| build-01/integrated-runtime-arm64-addon.tar.gz | 7583132 | affc003db1279ad76fd64f237c6f7c1e057d35d09ae4ceac03ba59b507303989 |
| build-01/runtime/bin/linux_direct16 | 602544 | 998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5 |
| build-01/make/aarch64/x64-sse-scalar-moves | 1129776 | 130c75ea318d30e46285714b51a0ef0ba8cfdba7e53f6c92823ea02f9bfd873e |

Archive audit verified 27 regular files and four symbolic links, gzip integrity, exact member inventory, ELF machine types, manifest, source tree and test binaries. Eight library entries (four real files and four symlinks) are unchanged versus native10. Therefore no library replacement is needed solely for this CPU fix; actual physical seals must still be verified before using existing libraries.

The original G02 diagnostic readiness and Xorg scripts were read again; no new physical result is inferred. Preserve the unchanged diagnostic initramfs and original Ubuntu image for the comparable G03 attempt. Do not skip the MOVD physical regression gate or claim success from QEMU.

## Remaining blocker and scope

No G03 launch, physical native11 execution, Xorg session, KDE desktop, or guest accelerated rendering has been established. USB serial recovery was previously blocked and has not been retried or bypassed. The old queue remains disconnected, with rejected command 0213 pending. No new receiver or physical command sent in this cycle. The package is ready for physical qualification when authorized access is restored; do not reboot or replay an uncertain command. No guest modifications, SD/IPL/slot A changes or new automations.
