# Reproducing the P0 musl shell input

The independent clean build in `p0-musl-repro-95a3` reproduced the original musl BusyBox and initramfs **byte for byte**. It extracted fresh sources, rebuilt musl and BusyBox, validated the enabled applets, ran a hosted shell/arithmetic smoke check, and invoked the unchanged shell image builder. All nine steps succeeded in 52.159 seconds.

| Output | Bytes | SHA256 |
|---|---:|---|
| Static x86-64 BusyBox | 214824 | `993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333` |
| `initramfs-shell.cpio.gz` | 118215 | `76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08` |
| Clean recipe | 13357 | `34500dc67f79caa52dd6afbf626108c1acf8bd37ab37880f45b2ca730723a4be` |
| Complete build-evidence archive | 103643 | `0b1580c776641f4f31cc1bb9f8857b0e89a450fc1a2770ef65a2fcc106ed1cfa` |

The musl static library, final BusyBox configuration, UAPI manifest, generated applet table and complete initramfs manifest also match the originals. The original build directory was read only during this work; its recorded input/output hashes were checked again afterward. No source download, package installation, hardware operation or guest run was performed by this recipe. This reproduction result is separate from the physical acceptance test.

## Recipe and environment

`build-minimal-musl-shell.py` accepts explicit existing source/tool paths and refuses an existing output directory. It uses musl 1.2.5, BusyBox 1.37.0, the existing GCC 14 toolchain and GNU make, an existing BusyBox bzip2 helper, and an isolated UAPI include directory. It pins source, toolchain, final configuration, builder and expected output hashes.

The compiler flags are exactly `-O2 -fno-tree-vectorize -fno-tree-slp-vectorize`. These disable GCC automatic vectorization; they are not a claim that every library/object byte is free of SIMD instructions. `SOURCE_DATE_EPOCH=1735689600`, `KCONFIG_NOTIMESTAMP=1` and `LC_ALL=C` are fixed. The original shell builder and its INIT are unchanged, with builder SHA256 `4efcce8f7537cbcc6ba0a375ca78a491787f18dd7f4f374395f82509af28801b`.

BusyBox's Kconfig is configured through `allnoconfig`, explicit option replacement, then `oldconfig`. This version does not apply the attempted KCONFIG_ALLCONFIG shortcut. `CONFIG_BUSYBOX=n` deliberately omits the general `--list` interface, so validation reads the generated applet table and exercises direct `busybox sh` dispatch. The final set has 16 applets; the image's twelve required applet links are all present.

The exact executed arguments and path/hash inventory are in `musl-repro-evidence/launch.json` and `build-result.json`. An equivalent command using the existing VM inputs is:

```sh
project=/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492
sdk=/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps

python3 build-minimal-musl-shell.py \
  --output "$project/p0-musl-repro-next" \
  --musl-archive "$project/p0-musl-shell-95a313b70492/sources/musl-1.2.5.tar.gz" \
  --busybox-archive "$project/p0-host-busybox-arm64-0614b9b/source/busybox_1.37.0.orig.tar.bz2" \
  --cc "$project/p0-tiny-linux-6.12.117/bin/cc" \
  --make "$project/p0-tiny-linux-6.12.117/tools/usr/bin/make" \
  --host-deps "$sdk" \
  --host-busybox "$project/p0-shell-input-0614b9b/extracted/usr/bin/busybox" \
  --image-builder "$project/p0-reference-e4d1e19-95a313b70492/variant-19f53a8/source/tools/linux/make_shell_initramfs.py" \
  --jobs 2
```

Use a new sibling output name for another build. The recipe preserves failed partial outputs for diagnosis and never resumes from the original build's objects. Musl's `make install` targets only the newly created local prefix, not system directories.

## Preserved evidence

`musl-repro-evidence.tgz` contains 23 files: the exact recipe, launch/build receipts, all nine step logs, compiler configuration, BusyBox configuration/miniconfig, generated applet table, UAPI manifest, image manifest, helper scripts, original-inputs-unchanged receipt and original image-validation receipt. `evidence-files.json` verifies all 22 other entries. The locally extracted copy is `musl-repro-evidence/`.

Independent review is preserved separately in `musl-reproduction-independent-review.json`, SHA256 `2c50865cf726e84639391436b845ea185e20cf092e6186da0ee38be8616965f6`. The reviewer checked the recipe, all step results/log hashes, byte equality of the outputs, original failure receipts, actual compiler/sysroot and unchanged source files against both archives. No edits were requested.

The original glibc BusyBox image and later primary-core diagnostics remain separate artifacts. This reproducible musl image is the alternative used with runtime source `19f53a8` for the physical shell attempt; this document does not attribute that physical run to newer core `796464f`.
