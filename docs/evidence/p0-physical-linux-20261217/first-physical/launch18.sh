#!/p0/busybox sh
B=/p0/busybox
D=/run/p0/sample-18
printf '5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7  /run/p0/bzImage-minimal612\nd1ba9f0f19965642b1efa8aa4b6f9170007626094a98acb5198cd7c93c9fc49b  /run/p0/ld16-pointer95a3\nf70507a9ce1f00baac2b7b4c6b087221154edade07dabd3509e5e231515b355c  /guest/initramfs.gz\n' | "$B" sha256sum -c - || exit 2
"$B" mkdir "$D" || exit 2
"$B" mkfifo "$D/input" || exit 2
exec 8<>"$D/input" || exit 2
printf '%s\n' '/p0/busybox timeout -s TERM -k 5 600 /run/p0/ld16-pointer95a3 /run/p0/bzImage-minimal612 /guest/initramfs.gz 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --cmdline="console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable"' > "$D/command.txt"
"$B" cat /proc/uptime > "$D/start"
"$B" timeout -s TERM -k 5 600 /run/p0/ld16-pointer95a3 /run/p0/bzImage-minimal612 /guest/initramfs.gz 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --cmdline='console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable' < "$D/input" 8>&- > "$D/serial.log" 2> "$D/runner.log" &
p0_runner_pid=$!
printf '%s\n' "$p0_runner_pid" > "$D/runner-pid"
wait "$p0_runner_pid"
p0_raw_status=$?
"$B" cat /proc/uptime > "$D/end"
printf '%s\n' "$p0_raw_status" > "$D/raw-status.tmp"
"$B" mv "$D/raw-status.tmp" "$D/raw-status"
exec 8>&-
printf 'SAMPLE18_COMPLETE status=%s\n' "$p0_raw_status"





