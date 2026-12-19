# Native11 integrated build — 2026-12-19

## Published source and CI

Skrillex PR #1717 remains on eb8e343d44fd297e2dee77eefabb5450288d1913, tree c55520da489697983255c5db4d6cdce1b2e32bf4, with parent 212fe0ea3f0a2e3991fc3c0904e645c66b532a04. All five pull-request workflows completed successfully: 50532433724, 50532433722, 50532434035, 50532434040, 50532433711. The exact published commit was fetched and checked out, clean, in /home/mirbi/skrillex-g02-movd-20261219. Local equivalent e69ee4e629c57c28f3bf70304430b5241e71ab3e remains preserved in its local branch.

New isolated laptop directory: Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-native11-20261219-01. Source bundle 6308851 bytes, SHA256 444a10f83a7837c511515abef0161a5ec5f2c328199480b947d5d81d2bea3395. Bundle head exactly the published source commit.

Reused unchanged integrated builder from Exoboot c7ca0feda86b6cb86e9f4724618ed055da66d092, SHA256 0aa0bed1bb8bc1200240575b2f2ad404f95d1a6caa436b27de83e0fedfb6813f; native source archive c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0; native_source_archive.py 54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a; fixed_cache_diagnostics.py 603a8eeab17dc9365d454d53c850fd3783d4b6f7d54cdb018e2fa96c9b0666b6. All actual file hashes verified.

## Actual build

Started exactly once 20:23:51 UTC (22:23:51 Kyiv), WSL supervisor PID 93587/start tick 10533301/boot 099d7ab4-fe97-48db-b7f3-46d2128d2af7. Windows available memory 4397629440 bytes; WSL available threshold 3 GiB passed. Nice 19, per-process 4 GiB address-space limit, make -j2. No competing builder observed before start. Source and native10 not overwritten. Driver run_native11.py SHA256 4839b97c7ff54a60576e39d9a43eaa995870ccd47fe76872733e6bb98eb0e990. Status and logs in the new directory, output build-01.

At 20:24:43 UTC: state building, first 11 commands complete with expected status 0; exact names/status match native10 prefix, all 22 raw stream hashes checked. No completion claim.

Driver requires all 147 inherited command outcomes (including expected negative tests) and 294 raw stream hashes, manifest file hashes, archive/binary digest, and exact source identity. It then runs extra full-profile MOVD/MOVQ controls using new build's ARM and AMD64 libraries; only a completed native11-audit.json with pass=true is admission evidence. Independent final review still needed before any physical transfer.

## Physical boundary

G02 remains closed as recorded in G02-closed-MOVD-handoff.md. Old serial receiver disconnected-or-error, last sent 0212, rejected pending 0213 must not be replayed. An attempted new exclusive empty serial receiver start was blocked by the tool safety system; it was not retried and no new serial commands were sent. Do not work around that refusal. Physical channel restoration and physical AArch64 execution remain separate, uncompleted prerequisites. No G03 launch, no slot A/IPL/SD/source guest changes. Do not repeat the build blindly; inspect owner identity and status first. No additional automation created.

Next gate: audit actual native11 output, then qualify the MOVD/MOVQ controls on the physical Switch when authorized transport is available. G03 must start only once with verified runtime, original read-only image and existing guest display path. Xorg, KDE and guest accelerated 3D remain unconfirmed.
