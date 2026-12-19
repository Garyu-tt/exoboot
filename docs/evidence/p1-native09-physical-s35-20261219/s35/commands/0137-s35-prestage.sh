B=/p0/busybox; D=/run/p0/p1-stock-amd64v1-s35-01; C=/run/p0/p1-native09-cpu-control-01
if [ ! -e "$D/prestage0137.status" ] && [ "$($B cat "$C/run.status")" = 0 ] && [ ! -s "$C/run.stderr" ] && printf '811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583  %s/launcher.sh\n' "$D" | $B sha256sum -c -; then $B sh "$D/launcher.sh" prestage --capture-once > "$D/prestage0137.stdout" 2> "$D/prestage0137.stderr"; printf '%s\n' "$?" > "$D/prestage0137.status"; $B cat "$D/prestage0137.status" "$D/prestage0137.stdout" "$D/prestage0137.stderr"; fi
printf 'S35_PRESTAGE0137_END\n'

