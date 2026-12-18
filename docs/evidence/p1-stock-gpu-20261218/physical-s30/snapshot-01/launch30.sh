#!/p0/busybox sh
# One bounded physical driver gate, using the original Ubuntu kernel/modules.
# The initramfs is a separate diagnostic fixture, not full guest acceptance.
# All writes go to a new RAM sample; no SD mount or slot operation occurs.
# Arguments pin the exact staged runtime, manifest, and complete input list.
set -fu
umask 077
B=/p0/busybox
P=/run/p0/p1-a6a743
D=/run/p0/sample-30
F=$P/s30
G=$P/native-runtime-v1
E=$P/egl
V=$P/virgl
R=$G/bin/linux_direct16
L=$E/lib/ld-linux-aarch64.so.1
K=$F/vmlinuz-6.8.0-151-generic
I=$F/initramfs-p1-stock-gpu-6.8.0-151.cpio.gz
C=$F/native-runtime-v1-inputs.sha256

[ "$#" -eq 3 ] || exit 2
for p1_hash in "$@"; do
    [ "${#p1_hash}" -eq 64 ] || exit 2
    case "$p1_hash" in *[!0-9a-f]*) exit 2;; esac
done
[ "$("$B" cat /proc/sys/kernel/random/boot_id)" = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' ] || exit 2
[ "$("$B" uname -m)" = aarch64 ] || exit 2
[ "$("$B" awk '/^MemAvailable:/{print $2}' /proc/meminfo)" -ge 2500000 ] || exit 2
[ ! -e "$D" ] && [ -x "$R" ] && [ -x "$L" ] && [ -s "$E/nvidia.json" ] || exit 2
printf '%s  %s\n%s  %s\n%s  %s\n' "$1" "$R" "$2" "$G/MANIFEST.json" "$3" "$C" | "$B" sha256sum -c - || exit 2
printf '%s  %s\n%s  %s\n%s  %s\n' \
    de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b "$L" \
    fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be "$K" \
    59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550 "$I" | "$B" sha256sum -c - || exit 2
"$B" sha256sum -c "$C" || exit 2
"$B" mkdir "$D" || exit 2
"$B" cp "$0" "$D/launch30.sh" || exit 2
"$B" cp "$C" "$D/expected-inputs.sha256" || exit 2
"$B" cp "$G/MANIFEST.json" "$D/runtime-manifest.json" || exit 2
"$B" mkfifo "$D/input" || exit 2
exec 8<>"$D/input" || exit 2
"$B" cat /proc/sys/kernel/random/boot_id > "$D/host-boot-id"
"$B" uname -a > "$D/host-uname"
"$B" cat /proc/meminfo > "$D/host-meminfo-before"
"$B" cat /proc/mounts > "$D/host-mounts-before"
"$B" cat /proc/modules > "$D/host-modules-before"
"$B" cat /proc/bus/input/devices > "$D/host-input-before"
"$B" sha256sum "$R" "$L" "$K" "$I" "$C" > "$D/input.sha256"
"$B" cat /proc/uptime > "$D/start"
"$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$D/start.utc"

# Keep dynamic libraries private to the already qualified native GPU stack.
# No global linker, service, network profile or guest renderer settings change.
unset LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_LOADER_DRIVER_OVERRIDE
export __EGL_VENDOR_LIBRARY_FILENAMES="$E/nvidia.json"
set -- "$L" --inhibit-cache --library-path "$G/lib:$V/lib:$E/lib" "$R" \
    "$K" "$I" 1536 8000000000 native \
    --extended-boot-budget --max-calls=1100000 --progress=4000000 \
    --profile16 --serial-stdin --rtc-host --native-kernel-zstd \
    --gpu-virgl=gl --gpu-output=720x1280:90 \
    --cmdline='console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable'
printf '%s\0' "$@" > "$D/argv.nul"
printf '%s\n' "$@" > "$D/argv.txt"
printf '%s\n' '__EGL_VENDOR_LIBRARY_FILENAMES=/run/p0/p1-a6a743/egl/nvidia.json' > "$D/environment.txt"
printf '%s\n' 'wall_seconds=7200 kill_grace_seconds=5 memory_mib=1536 retired_limit=8000000000 max_calls=1100000' > "$D/limits.txt"
ulimit -c 0
"$B" timeout -s TERM -k 5 7200 "$@" < "$D/input" 8>&- > "$D/serial.log" 2> "$D/runner.log" &
p1_runner_pid=$!
printf '%s\n' "$p1_runner_pid" > "$D/runner-pid"
wait "$p1_runner_pid"
p1_raw_status=$?
"$B" cat /proc/uptime > "$D/end"
"$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$D/end.utc"
"$B" cat /proc/meminfo > "$D/host-meminfo-after"
"$B" cat /proc/mounts > "$D/host-mounts-after"
"$B" sha256sum "$R" "$L" "$K" "$I" "$C" > "$D/output-inputs.sha256"
printf '%s\n' "$p1_raw_status" > "$D/raw-status.tmp"
"$B" mv "$D/raw-status.tmp" "$D/raw-status"
exec 8>&-
printf 'SAMPLE30_COMPLETE status=%s\n' "$p1_raw_status"
