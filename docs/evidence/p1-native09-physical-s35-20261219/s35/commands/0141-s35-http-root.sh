B=/p0/busybox; D=/run/p0/p1-stock-amd64v1-s35-01; S=$D/sample-35; H=$D/live-http-01
umask 077
if [ "$($B cat "$S/runner-pid")" = 24167 ] && [ ! -e "$H" ] && $B mkdir "$H"; then printf 'A:172.31.0.1\nD:*\n' > "$H/httpd.conf"; for n in runner.log serial.log memory-samples.tsv runner-pid runner-start.stat start.utc host-boot-id raw-status end.utc completion.json supervisor.stdout supervisor.stderr; do $B ln -s "$S/$n" "$H/$n" || break; done; $B ln -s /proc/24167/stat "$H/current-runner.stat"; $B ln -s /proc/24167/cmdline "$H/current-runner.cmdline"; fi
printf 'S35_HTTP0141_END\n'

