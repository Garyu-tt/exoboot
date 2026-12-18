#!/p0/busybox sh
B=/p0/busybox
D=/run/p0/sample-27
printf '5e43f34f7364836e86267b5510000188c989d9117b08acf325db2f5ac85e7db7  /run/p0/bzImage-minimal612\n7b60e42f90de5e1383891d59a32bc30f8c9f8ce1da7525da353ad88228f9117d  /run/p0/ld16-pcm2695a3\n76702db13b3abcbac341b2cc5998bf0cc092649409f316500b76d45d5128eb08  /run/p0/initrd-musl95a3.gz\n' | "$B" sha256sum -c - || exit 2
"$B" mkdir "$D" || exit 2
"$B" mkfifo "$D/input" || exit 2
exec 8<>"$D/input" || exit 2
printf '%s\n' '/p0/busybox timeout -s TERM -k 5 600 /run/p0/ld16-pcm2695a3 /run/p0/bzImage-minimal612 /run/p0/initrd-musl95a3.gz 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --cmdline="console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable"' > "$D/command.txt"
"$B" cat /proc/uptime > "$D/start"
"$B" timeout -s TERM -k 5 600 /run/p0/ld16-pcm2695a3 /run/p0/bzImage-minimal612 /run/p0/initrd-musl95a3.gz 1536 3200000000 native --profile16 --max-calls=440000 --progress=4000000 --serial-stdin --cmdline='console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable' < "$D/input" 8>&- > "$D/serial.log" 2> "$D/runner.log" &
p0_runner_pid=$!
printf '%s\n' "$p0_runner_pid" > "$D/runner-pid"
wait "$p0_runner_pid"
p0_raw_status=$?
"$B" cat /proc/uptime > "$D/end"
printf '%s\n' "$p0_raw_status" > "$D/raw-status.tmp"
"$B" mv "$D/raw-status.tmp" "$D/raw-status"
exec 8>&-
printf 'SAMPLE27_COMPLETE status=%s\n' "$p0_raw_status"





