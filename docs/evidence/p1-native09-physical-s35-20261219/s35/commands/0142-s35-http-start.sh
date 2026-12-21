B=/p0/busybox; H=/run/p0/p1-stock-amd64v1-s35-01/live-http-01
if [ -d "$H" ] && [ ! -e "$H/server.pid" ]; then (trap '' HUP; exec 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; exec $B setsid $B timeout -s TERM -k 2 16200 $B httpd -f -p 172.31.0.2:26388 -h "$H" -c "$H/httpd.conf") < /dev/null > "$H/server.log" 2>&1 & printf '%s\n' "$!" > "$H/server.pid"; fi
$B cat "$H/server.pid" "$H/server.log"
printf 'S35_HTTP0142_END\n'

