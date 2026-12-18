# Physical sample 27: pinned boot artifacts

This bundle preserves the exact runtime, guest kernel, musl shell image and launch script used for physical sample 27. The runtime source is **`19f53a8d2926f6ae1d70a9bd503b45d6a2170ce8`**, tree **`3503f5a647ef346e73b9ddd15f6d0115e3b50fb0`**. The later primary-core candidate `796464f` was not used for this physical run.

The root operator has reported `/init`, an interactive command/response challenge, `uname -m` returning `x86_64`, kernel release `6.12.117-skrillex-p0`, arithmetic result `346`, a subsequent prompt, and the same output in the physical Switch framebuffer. Final acceptance and independent evidence review belong to the separate physical checkpoint. This packaging operation only read existing remote files and wrote this new local bundle; it did not deploy, reboot, send guest input or operate the Switch.

## Verify the preserved bytes

From this directory, run `sha256sum -c SHA256SUMS`. The manifest inventories all payload and provenance files. The archive receipt outside the bundle records the final archive hash.

| Bundle file | Bytes | SHA-256 |
|---|---:|---|
| `boot/ld16-pcm2695a3` | 926936 | `7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d` |
| `boot/bzImage-minimal612` | 1168384 | `5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7` |
| `boot/initrd-musl95a3.gz` | 118215 | `76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08` |
| `launch27.sh` | See manifest | `5b53dcda4b1bd1bb92f22520e5539c217649cc6012b4cf57c8ca7da587c72043` |

The three boot payloads total **2,213,535 bytes**. The runtime is a static AArch64 executable for the ARM host; BusyBox inside the initramfs is a separate static x86-64 executable, 214824 bytes, SHA-256 `993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333`.

## Reproduce the launch

Use the existing Exoboot Companion / MEAPI workflow and prepared ARM64 Linux RAM host. The frozen launcher expects these verified file paths:

| Bundle input | Prepared host path |
|---|---|
| `boot/ld16-pcm2695a3` | `/run/p0/ld16-pcm2695a3` |
| `boot/bzImage-minimal612` | `/run/p0/bzImage-minimal612` |
| `boot/initrd-musl95a3.gz` | `/run/p0/initrd-musl95a3.gz` |
| Host BusyBox, already provided by the RAM host | `/p0/busybox` |

The exact command is retained in `launch27.sh`: 1536 MiB guest RAM, 3,200,000,000 instruction budget, native mode, Profile16, 440000-call limit, 4000000-instruction progress interval, serial input, and a 600-second external deadline with a 5-second kill grace. The guest command line is:

```text
console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable
```

The launcher verifies all three hashes, creates `/run/p0/sample-27` exclusively, holds its input FIFO open, saves the runner PID, and writes serial, runner and final status logs. It is an exact historical launcher: preserve the existing sample-27 directory. A later repeat needs a new sample directory in a separate reviewed launcher copy; do not overwrite this script or previous evidence. The 600-second bound is intentional and was not converted into a persistent service.

The guest console is UART. During the physical test the existing host fbcon route displayed the guest serial text; fb0 was resumed and the active console/backlight state was checked. This launcher itself saves UART output to a file. Host console mirroring, framebuffer state and the pre-existing Exoboot RAM boot environment are documented by the physical checkpoint and are not installed by this bundle. The working boot slot and rollback path remain external preserved inputs.

## Rebuild the runtime

`sources/skrillex-19f53a8.tar.gz` is a complete source snapshot, with no prerequisite Git delta. Its decompressed 6809600-byte tar has SHA-256 `a80166f40c3788ede72caf0d0b37efbab9f586f89e2b6cc9f2eb6d1ac43e7881`, exactly matching the original AArch64 build receipt. Extract it into a new directory and use the recorded toolchain:

```sh
mkdir skrillex-19f53a8-rebuild
tar -xzf sources/skrillex-19f53a8.tar.gz -C skrillex-19f53a8-rebuild
cd skrillex-19f53a8-rebuild
make -j2 CROSS_CC=aarch64-linux-gnu-gcc build/aarch64/ld16-fixed-replay
```

`evidence/runtime/build-receipt.json` pins GCC 15.2.0, the compiler and static libc hashes, source tar/tree, command and output. `build.log` records the actual Cortex-A57 flags, diagnostic gates and static link; `readelf.txt` verifies AArch64 and the absence of a dynamic section. No second AArch64 build or byte identity with another compiler is claimed here.

## Rebuild the guest kernel

The kernel is unmodified Debian Linux **6.12.117-1** with the resolved `recipes/linux-6.12.117-serial.config`, SHA-256 `2950548ec391eadca3bfcc1cb25df50b94761264289ed6203427626b63b5bc81`. The source tar SHA-256 is `3b8ee8eaec6ff5e1661343ff73ac04ce59d020f552f29543c02f571960d75345`; the source package SHA-256 is `9141325315c7f1eca682113d185a8c77c82814aa6e32f7e127e61d6106403835`.

`evidence/kernel/source-provenance.json` pins source and dependencies. `configure-final.json` records exact make arguments, tool hashes and environment. Use the existing recorded GCC 14.2 toolchain, unchanged source, resolved configuration and a fresh `O=` directory; run `olddefconfig`, require the same config hash, then run `bzImage` with the recorded environment and prefix maps. Epoch, Kbuild identity and locale settings are fixed there.

`recipes/kernel-build-clean-2.py` and its `configure.py` module are the exact archived recipe, retaining their original task-directory assumptions. They are provenance rather than a relocated installer. Do not execute them over an existing build or substitute the older request fragment for the final resolved config. `evidence/kernel/build-clean-2.json` and its log confirm a prior independent clean build matched bzImage, vmlinux, System.map, config and compile.h byte for byte. The original kernel README is preserved for historical build context; its earlier 128 MiB launch plan is superseded for sample 27 by the frozen launcher above.

## Rebuild the shell image

Use `recipes/build-minimal-musl-shell.py`, the original unchanged `recipes/make_shell_initramfs.py`, and the existing pinned musl 1.2.5 / BusyBox 1.37.0 archives and GCC 14 toolchain. The parameterized command and exact dependency paths are in `recipes/MUSL_REPRODUCTION.md`; point `--image-builder` to the bundled original builder. Choose a new output directory. The clean recipe refuses an existing output and verifies source, compiler, config, builder and expected output hashes.

The recipe fixes `SOURCE_DATE_EPOCH=1735689600`, `KCONFIG_NOTIMESTAMP=1`, `LC_ALL=C` and `-O2 -fno-tree-vectorize -fno-tree-slp-vectorize`. The final config and miniconfig are included. `recipes/init` is extracted from the exact image and preserves its shell loop unchanged.

The second clean build produced byte-identical BusyBox, initramfs, image manifest, final config, musl libc.a, UAPI manifest and applet table. All nine step logs and receipts are in `evidence/musl/musl-repro-evidence.tgz`; the standalone result and independent review are beside it. This result is tied to the recorded toolchain and environment. Kernel/musl/BusyBox source archives and toolchain binaries remain at the recorded existing paths and are not duplicated in this compact bundle.

## Physical evidence linkage

`evidence/physical27-proof-index.json` records the existing root-exported serial/acceptance archive and framebuffer artifacts by size and SHA-256. Those proof artifacts are maintained separately by the physical checkpoint owner. Framebuffer evidence is a read-only capture of actual pixels and display-state readbacks, not an optical photograph. This bundle preserves build and launch reproducibility; the root operator and independent reviewer issue the final physical acceptance result.
