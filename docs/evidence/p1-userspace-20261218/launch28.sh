#!/p0/busybox sh
# Physical P1 dynamic userspace trial; accepted S27 paths stay unchanged.
B=/p0/busybox
D=/run/p0/sample-28
R=/run/p0/p1-a6a743/ld16-e190f7f
K=/run/p0/bzImage-minimal612
I=/run/p0/p1-a6a743/initrd-p1-userspace.gz
[ "$("$B" cat /proc/sys/kernel/random/boot_id)" = '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' ] || exit 2
[ "$("$B" awk '/^MemAvailable:/{print $2}' /proc/meminfo)" -ge 2500000 ] || exit 2
printf '54395c0f5c77aab58a79b5ce78469c0a36fa1105f54ec58b58a757a480690c23  %s\n5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7  %s\nc508233d6ca2400c98e4a61b8cae39463b35d4a9a6b1ff3ae8e39ea99c517940  %s\n' "$R" "$K" "$I" | "$B" sha256sum -c - || exit 2
"$B" mkdir "$D" || exit 2
"$B" mkfifo "$D/input" || exit 2
exec 8<>"$D/input" || exit 2
"$B" cat /proc/sys/kernel/random/boot_id > "$D/host-boot-id"
"$B" cat /proc/meminfo > "$D/host-meminfo-before"
"$B" cat /proc/uptime > "$D/start"
printf '%s\n' '/p0/busybox timeout -s TERM -k 5 600 /run/p0/p1-a6a743/ld16-e190f7f /run/p0/bzImage-minimal612 /run/p0/p1-a6a743/initrd-p1-userspace.gz 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --cmdline="console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable"' > "$D/command.txt"
"$B" timeout -s TERM -k 5 600 "$R" "$K" "$I" 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --cmdline='console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable' < "$D/input" 8>&- > "$D/serial.log" 2> "$D/runner.log" &
p1_runner_pid=$!
printf '%s\n' "$p1_runner_pid" > "$D/runner-pid"
wait "$p1_runner_pid"
p1_raw_status=$?
"$B" cat /proc/uptime > "$D/end"
printf '%s\n' "$p1_raw_status" > "$D/raw-status.tmp"
"$B" mv "$D/raw-status.tmp" "$D/raw-status"
exec 8>&-
printf 'SAMPLE28_COMPLETE status=%s\n' "$p1_raw_status"
