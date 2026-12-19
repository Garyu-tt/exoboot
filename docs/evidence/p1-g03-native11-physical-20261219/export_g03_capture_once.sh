#!/p0/busybox sh
# One manual operation after completion, on the existing USB-only server.
# No signal, guest action, new listener, wildcard export or log duplication.
set -efu
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g03-01
S=$D/sample-g03
H=$D/live-http-01
A=$S/capture-request-01
C=$S/capture-01
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
fail() { echo "G03_EXPORT_REFUSED $1" >&2; exit 2; }
canonical() { [ ! -L "$1" ] && [ "$("$B" readlink -f "$1")" = "$1" ]; }
private() { canonical "$1" && [ -d "$1" ] && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
regular() {
    canonical "$1" && [ -f "$1" ] && [ "$("$B" stat -c '%u:%h' "$1")" = 0:1 ] &&
    [ "$("$B" stat -c %s "$1")" -ge "$2" ] && [ "$("$B" stat -c %s "$1")" -le "$3" ]
}
pinned() {
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    [ "$("$B" cat "$S/host-boot-id")" = "$BOOT" ] &&
    [ "$("$B" cat "$S/start.utc")" = 2026-12-19T21:35:29Z ] &&
    [ "$("$B" cat "$S/runner-pid")" = 24731 ] &&
    [ "$("$B" awk '{print $1,$22}' "$S/runner-start.stat")" = '24731 16894479' ] &&
    [ "$("$B" cat "$H/server.pid")" = 24800 ] &&
    [ "$("$B" awk '{print $1,$22}' /proc/24800/stat)" = '24800 16900642' ] &&
    printf 'A:172.31.0.1\nD:*\n' | "$B" cmp -s - "$H/httpd.conf"
}
files() {
    "$1" "$C/frame.json" frame.json 1 4096 &&
    "$1" "$C/frame.ppm" frame.ppm 2764816 2764816 &&
    "$1" "$A/request.txt" capture-request.txt 1 1024 &&
    "$1" "$A/signal-status.txt" capture-status.txt 2 2 &&
    "$1" "$A/preclient-producer.txt" preclient-producer.txt 2 11
}
admit() { regular "$1" "$3" "$4" && [ ! -e "$H/$2" ] && [ ! -L "$H/$2" ]; }
publish() {
    admit "$@" && "$B" ln "$1" "$H/$2" &&
    [ "$("$B" stat -c '%d:%i' "$1")" = "$("$B" stat -c '%d:%i' "$H/$2")" ] &&
    "$B" sha256sum "$H/$2"
}
[ "$#" = 1 ] && [ "$1" = COMPLETED_G03_ONLY ] || fail arguments
for n in "$D" "$S" "$H" "$A" "$C"; do private "$n" || fail directory; done
regular "$H/httpd.conf" 17 17 && pinned || fail owner
files admit || fail sources_or_collision
printf 'nonce=07bb8ffa632a4356a37262f90aea9920\npid=24731\nstarttime=16894479\nsignal=SIGUSR2\n' |
    "$B" cmp -s - "$A/request.txt" || fail intent
printf '0\n' | "$B" cmp -s - "$A/signal-status.txt" || fail status
"$B" awk 'NR!=1 || !/^[1-9][0-9]*$/ {bad=1} END{exit(bad || NR!=1)}' "$A/preclient-producer.txt" || fail baseline
[ "$("$B" head -c 16 "$C/frame.ppm")" = "$(printf 'P6\n720 1280\n255\n')" ] || fail header
"$B" grep -q '^{"schema":"p1-composed-resource-capture-v1","kind":"resource",' "$C/frame.json" || fail metadata
[ "$("$B" grep -c '^native-presenter capture=complete ' "$S/runner.log")" = 1 ] || fail incomplete
[ "$("$B" grep -c '^G02_XORG_CLIENT_DISPATCHED nonce=07bb8ffa632a4356a37262f90aea9920 .* authenticated_xdpyinfo=0 ' "$S/serial.log")" = 1 ] || fail client
pinned && "$B" mkdir "$S/capture-export-once" || fail reservation
files publish || fail partial_preserve
echo G03_EXPORT_LINKED_5
