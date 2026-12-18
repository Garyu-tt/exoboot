#!/p0/busybox sh
# One qualified module load in the already running RAM host; no boot/SD writes.
B=/p0/busybox
G=/run/p0/p1-a6a743/gpu
D=/run/p0/p1-a6a743/gpu-load-01
F=/sys/module/firmware_class/parameters/path
[ "$("$B" cat /proc/sys/kernel/random/boot_id)" = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' ] || exit 2
[ "$("$B" uname -r)" = '4.9.140-l4t' ] || exit 2
[ -f /run/p0/sample-28/raw-status ] || exit 2
[ ! -e /sys/module/nvgpu ] || exit 2
[ -r "$F" ] && [ -w "$F" ] || exit 2
printf '8ec7311330cfa843205d9184b15d2c1c3a3c09adb9c1105273300a54ffc20356  %s\n' "$G/modules/nvgpu.ko" | "$B" sha256sum -c - || exit 2
"$B" mkdir "$D" || exit 2
"$B" cat "$F" > "$D/firmware-path.before"
"$B" cat /proc/uptime > "$D/start"
"$B" cat /proc/sys/kernel/random/boot_id > "$D/host-boot-id"
"$B" uname -a > "$D/uname"
"$B" dmesg > "$D/dmesg.before"
"$B" cat /proc/modules > "$D/modules.before"
"$B" sha256sum "$G"/lib/firmware/gm20b/* "$G"/lib/firmware/tegra21x/* > "$D/firmware-sha256"
printf '%s\n' "$G/lib/firmware" > "$F" || exit 2
"$B" timeout -s TERM -k 2 30 "$B" insmod "$G/modules/nvgpu.ko" > "$D/insmod.stdout" 2> "$D/insmod.stderr"
p1_module_status=$?
printf '%s\n' "$p1_module_status" > "$D/insmod.status"
if [ "$p1_module_status" -ne 0 ]; then "$B" cat "$D/firmware-path.before" > "$F"; fi
"$B" cat "$F" > "$D/firmware-path.after"
"$B" cat /proc/modules > "$D/modules.after"
"$B" readlink /sys/bus/platform/devices/57000000.gpu/driver > "$D/driver.after" 2>&1
"$B" ls -l /dev/nvhost* /dev/nvmap > "$D/nodes.after" 2>&1
"$B" dmesg > "$D/dmesg.after"
"$B" cat /proc/uptime > "$D/end"
printf 'P1_GPU_MODULE_STATUS=%s\n' "$p1_module_status"
"$B" cat "$D/insmod.stderr" "$D/driver.after" "$D/nodes.after"
"$B" tail -n 25 "$D/dmesg.after"
exit "$p1_module_status"
