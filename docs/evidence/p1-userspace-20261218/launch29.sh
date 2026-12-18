#!/p0/busybox sh
# Physical S29: unchanged Alpine files and ordinary virtio-blk on a diagnostic kernel.
# This does not qualify the original distribution kernel, networking or graphics.
# Single-use RAM paths. Accepted S27 and SD configuration stay unchanged.
set -fu
umask 077
B=/p0/busybox
D=/run/p0/sample-29
F=/run/p0/p1-a6a743/s29
R=$F/ld16-12c7a27
K=$F/bzImage-p1-6.12.117
I=$F/initramfs-p1-alpine-block.cpio.gz
O=$F/virtio-block-original.ext4
[ "$("$B" cat /proc/sys/kernel/random/boot_id)" = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' ] || exit 2
[ "$("$B" awk '/^MemAvailable:/{print $2}' /proc/meminfo)" -ge 2500000 ] || exit 2
printf 'ded18134789a6906cbdbab64718d4b67a54c2307e63c9142b8b340c168930197  %s\nde3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59  %s\n52e334f772f384a4e24788145b75d37636f248da0d7cc761cbaec48f999c84bd  %s\naa09d16805e6f39f58965c0af3e2cb3020889d4eb0e27cbc72c20ae1fd30d44c  %s\n' "$R" "$K" "$I" "$O" | "$B" sha256sum -c - || exit 2
"$B" mkdir "$D" || exit 2
"$B" cp "$O" "$D/virtio-block.ext4" || exit 2
printf 'aa09d16805e6f39f58965c0af3e2cb3020889d4eb0e27cbc72c20ae1fd30d44c  %s\n' "$D/virtio-block.ext4" | "$B" sha256sum -c - || exit 2
"$B" mkfifo "$D/input" || exit 2
exec 8<>"$D/input" || exit 2
"$B" cat /proc/sys/kernel/random/boot_id > "$D/host-boot-id"
"$B" cat /proc/meminfo > "$D/host-meminfo-before"
"$B" cat /proc/mounts > "$D/host-mounts-before"
"$B" sha256sum "$R" "$K" "$I" "$O" "$D/virtio-block.ext4" > "$D/input.sha256"
"$B" cat /proc/uptime > "$D/start"
printf '%s\n' '/p0/busybox timeout -s TERM -k 5 900 /run/p0/p1-a6a743/s29/ld16-12c7a27 /run/p0/p1-a6a743/s29/bzImage-p1-6.12.117 /run/p0/p1-a6a743/s29/initramfs-p1-alpine-block.cpio.gz 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --disk-rw=/run/p0/sample-29/virtio-block.ext4 --cmdline="console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable"' > "$D/command.txt"
ulimit -c 0
"$B" timeout -s TERM -k 5 900 "$R" "$K" "$I" 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --disk-rw="$D/virtio-block.ext4" --cmdline='console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable' < "$D/input" 8>&- > "$D/serial.log" 2> "$D/runner.log" &
p1_runner_pid=$!
printf '%s\n' "$p1_runner_pid" > "$D/runner-pid"
wait "$p1_runner_pid"
p1_raw_status=$?
"$B" cat /proc/uptime > "$D/end"
"$B" sha256sum "$O" "$D/virtio-block.ext4" > "$D/output.sha256"
"$B" cat /proc/meminfo > "$D/host-meminfo-after"
"$B" cat /proc/mounts > "$D/host-mounts-after"
printf '%s\n' "$p1_raw_status" > "$D/raw-status.tmp"
"$B" mv "$D/raw-status.tmp" "$D/raw-status"
exec 8>&-
printf 'SAMPLE29_COMPLETE status=%s\n' "$p1_raw_status"
