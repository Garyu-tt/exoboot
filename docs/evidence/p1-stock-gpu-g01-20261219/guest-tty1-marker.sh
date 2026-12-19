#!/bin/sh
# Send through the existing G01 guest prompt with sh -s; do not edit initramfs.
# Operator prerequisites: exact live G01 owner/boot/start, empty pending input,
# observed P1GPU-DRIVER-PASS and skrillex-stock-gpu# prompt. Never timed input.
# Only writes are ANSI text to guest /dev/tty1 and the standard VT switch.
set -u
fail() { printf 'G01_GUEST_MARKER_REFUSED %s\n' "$1" >&2; exit 2; }
[ "$#" -eq 2 ] || fail arguments
nonce=$1 phase=$2
[ "${#nonce}" -eq 32 ] || fail nonce
case "$nonce" in *[!0-9a-f]*) fail nonce;; esac
case "$phase" in A) colour=42;; B) colour=44;; *) fail phase;; esac
B=/bin/busybox
[ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = x86_64 ] &&
    [ "$("$B" uname -r)" = 6.8.0-151-generic ] || fail guest_identity
printf '%s  %s\n' \
    79d467dc5399af090177ee0ec8ab2610e4107660188b0080edc7884aaadb67fb /init \
    3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b /bin/busybox \
    3f40e2d987a37e239a680bf74b075882b4fa0a061749648dc97a089c6c333cc1 /p1/gpu-modules/virtio_dma_buf.ko \
    629242529fd5e8ae630ca6a07c99e81c0aeb5de06f1ce677efdbe007f3879ef5 /p1/gpu-modules/virtio-gpu.ko |
    "$B" sha256sum -c - || fail original_fixture
bound=0
for device in /sys/bus/virtio/devices/*; do
    [ -r "$device/device" ] || continue
    [ "$("$B" cat "$device/device")" = 0x0010 ] || continue
    driver=$("$B" readlink "$device/driver") || fail gpu_driver
    case "$driver" in */virtio_gpu) bound=$((bound + 1));; *) fail gpu_driver;; esac
done
[ "$bound" -eq 1 ] && [ -c /dev/fb0 ] && [ -c /dev/tty0 ] && [ -c /dev/tty1 ] &&
    [ "$("$B" cat /sys/class/graphics/fb0/name)" = virtio_gpudrmfb ] || fail guest_framebuffer
printf 'G01_GUEST_MARKER_BEGIN nonce=%s phase=%s\n' "$nonce" "$phase"
printf 'G01_GUEST_FRAMEBUFFER virtual_size=%s bits_per_pixel=%s\n' \
    "$("$B" cat /sys/class/graphics/fb0/virtual_size)" \
    "$("$B" cat /sys/class/graphics/fb0/bits_per_pixel)"
"$B" chvt 1 || fail chvt
[ "$("$B" cat /sys/class/tty/tty0/active)" = tty1 ] || fail active_vt
# Linux fbcon, executing inside the x86 guest, converts these characters and
# standard console colours into framebuffer updates. No host image is drawn.
printf '\033[0m\033[%sm\033[2J\033[H\033[97mG01  ORIGINAL X86 LINUX GUEST\n\nnonce %s\nphase %s\n\nUbuntu 6.8.0-151-generic / virtio_gpu / fbcon\n\033[0m' \
    "$colour" "$nonce" "$phase" > /dev/tty1 || fail tty_write
printf 'G01_GUEST_MARKER_WRITTEN nonce=%s phase=%s active=tty1 frame_claimed=false physical_panel_claimed=false\n' "$nonce" "$phase"
