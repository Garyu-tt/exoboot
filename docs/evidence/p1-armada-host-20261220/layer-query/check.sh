#!/bin/sh
# SPDX-License-Identifier: MIT
# Only compile the platform unit. Execute the local test with mock callbacks.
set -eu
cd "$(dirname "$0")"
: "$BUILD_ROOT" "$EGL_INCLUDE"
case "$BUILD_ROOT" in /*) ;; *) exit 2 ;; esac
case "$EGL_INCLUDE" in /*) ;; *) exit 2 ;; esac
export TMPDIR="$PWD" TEMP="$PWD" TMP="$PWD"
NV="$BUILD_ROOT/nvgldemo"
DRM="$BUILD_ROOT/drm-headers/include"
COMPAT="$BUILD_ROOT/native-drm-headers-compat.h"
pin() {
    [ "$(sha256sum < "$1" | cut -d' ' -f1)" = "$2" ] || exit 2
}
pin "$NV/nvgldemo_win_egldevice.c" d996f0c0b6ee4c5cdf89309e36d46ce685a2d9e0fa14d6d511f592514f3514b4
pin "$NV/nvgldemo_win_egldevice.h" 6832f8ce0d4846f813ba6db91ac302584da7bf761a48d02f217752e0904ffdbf
pin "$NV/nvgldemo_main.c" 7d0797217a4e161585444d14b1ea2e131ee3eeca1c35322e25a93722b684490f
pin "$NV/nvgldemo.h" fd25368be270a6a4648d97bcfe416ebf0fb5118a879b7e9d59f7e56e5f8db56b
pin "$COMPAT" 91e92a6f14b4a0eaf1f7e75636b9fbc21c6fc31fc0aef42cceb35b9b2656cf7c
pin "$EGL_INCLUDE/EGL/egl.h" a8918e33e83e225da181678268f5ea2d7fe74351d8812848b53b4a5ec00ad705
pin "$EGL_INCLUDE/EGL/eglext.h" a27173557c38f1875cd465e5691181f4f5bed5463f8aea0351fde31c7c4a901b
pin "$DRM/xf86drmMode.h" 96d7da4829bd41f41a3e26011c7cf9a63a597d66407f3348aa9bb2bd3712e2e2
pin "$DRM/libdrm/drm_mode.h" 3a5bad960e64a6374e046450dcb637145f4127950659a6429561d9d8faf4d14b
nice -n 19 aarch64-linux-gnu-gcc -std=gnu11 -Werror -O2 -pipe \
    -mcpu=cortex-a57 -mno-outline-atomics -DNVGLDEMO_HAS_DEVICE=1 \
    -DEGL_NO_PLATFORM_SPECIFIC_TYPES=1 -DGL_GLEXT_PROTOTYPES=1 -DEGL_EGLEXT_PROTOTYPES=1 \
    -I"$BUILD_ROOT/gles-headers" -I"$EGL_INCLUDE" -I"$DRM" -I"$DRM/libdrm" -I"$NV" \
    -include "$COMPAT" -c layer_query_egl.c -o /dev/null
echo 'AArch64 platform compilation PASS, no link or execution'
dir=$(mktemp -d "$PWD/fixture.XXXXXXXX")
trap 'rm -f -- "$dir/mock"; rmdir -- "$dir"' EXIT
for cc in gcc clang; do
    nice -n 19 "$cc" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -pipe \
      -DEGL_NO_PLATFORM_SPECIFIC_TYPES=1 -isystem "$EGL_INCLUDE" \
      -isystem "$DRM" -isystem "$DRM/libdrm" test_layer.c -o "$dir/mock"
    imports=$(nm -u "$dir/mock") || exit 2
    if printf '%s\n' "$imports" | grep -Eq 'egl|drm|NvGlDemo'; then exit 2; fi
    printf '%s ' "$cc"
    nice -n 19 "$dir/mock"
done
