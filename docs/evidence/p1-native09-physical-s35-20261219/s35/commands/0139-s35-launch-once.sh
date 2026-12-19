B=/p0/busybox; D=/run/p0/p1-stock-amd64v1-s35-01
if [ "$($B cat "$D/extract0138.status")" = 0 ] && [ ! -e "$D/launch0139.stdout" ] && [ ! -e "$D/sample-35" ] && printf '811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583  %s/launcher.sh\n' "$D" | $B sha256sum -c -; then $B sh "$D/launcher.sh" launch --capture-once > "$D/launch0139.stdout" 2> "$D/launch0139.stderr"; printf '%s\n' "$?" > "$D/launch0139.status"; $B cat "$D/launch0139.status" "$D/launch0139.stdout" "$D/launch0139.stderr"; fi
printf 'S35_LAUNCH0139_END\n'

