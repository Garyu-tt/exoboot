B=/p0/busybox; S=/run/p0/p1-stock-amd64v1-s35-01/sample-35
printf 'S35_IDENTITY0140_BEGIN\n'
for f in start.utc runner-pid runner-start.stat supervisor-pid host-boot-id raw-status end.utc; do printf '%s=' "$f"; if [ -f "$S/$f" ]; then $B cat "$S/$f"; else printf 'MISSING\n'; fi; done
p=$($B cat "$S/runner-pid"); $B cat /proc/$p/stat; $B tr '\0' ' ' < /proc/$p/cmdline; printf '\n'
$B cat "$S/final-admission/memory.json"
$B tail -n 4 "$S/runner.log"; $B tail -n 8 "$S/serial.log"
printf 'S35_IDENTITY0140_END\n'

