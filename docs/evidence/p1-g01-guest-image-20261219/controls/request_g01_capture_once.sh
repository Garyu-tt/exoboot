#!/p0/busybox sh
# Concrete G01 capture request. One signal to the verified existing runtime.
# No pixels are drawn and no guest input is sent here. Never retry this directory.
set -fu
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g01-01
S=$D/sample-g01
A=$S/capture-request-01
P=1944
START=14991244
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
NONCE=35d32ade3c254a2f29d608ff6499a0e7
R=/run/p0/p1-stock-amd64v1-s35-01/runtime/bin/linux_direct16
L=/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1
R_SHA=fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b
L_SHA=de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b
ARGV_SHA=7c7b3f960646ae0d959c8f92c465cbfffece738e9a21e32b61e5819a54ad0dc5
LAUNCHER_SHA=83c808b93a75a8ebe2cdd9ae1ce86b764c16a6ff9da4aad9774adbc13bd9f5cb
fail() { printf 'G01_CAPTURE_REFUSED %s\n' "$1" >&2; exit 2; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2{print $1;n++} END{exit(n!=1)}'; }
regular() { [ -f "$1" ] && [ ! -L "$1" ] && [ "$("$B" readlink -f "$1")" = "$1" ]; }
same_owner() {
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    [ "$("$B" cat "$S/host-boot-id")" = "$BOOT" ] &&
    [ "$("$B" cat "$S/runner-pid")" = "$P" ] &&
    [ "$("$B" cat "$S/start.utc")" = 2026-12-19T16:18:16Z ] &&
    [ ! -e "$S/raw-status" ] && [ ! -L "$S/raw-status" ] &&
    [ ! -e "$S/end.utc" ] && [ ! -L "$S/end.utc" ] &&
    [ "$("$B" readlink "/proc/$P/exe")" = "$L" ] &&
    [ "$("$B" sed 's/.*) //' "/proc/$P/stat" | "$B" awk '{print $20}')" = "$START" ] &&
    [ "$(sha "/proc/$P/cmdline")" = "$ARGV_SHA" ] &&
    [ "$("$B" stat -Lc '%d:%i' "/proc/$P/exe")" = "$("$B" stat -c '%d:%i' "$L")" ] &&
    kill -0 "$P" 2>/dev/null
}
handler_ready() {
    "$B" awk '
    function bit(s, i,n,v) {
        if(length(s)!=16 || s~/[^0-9a-fA-F]/) return -1;
        v=0;s=tolower(s);
        for(i=1;i<=length(s);i++) {
            n=index("0123456789abcdef",substr(s,i,1))-1;
            v=(v*16+n)%4096;
        }
        return (v>=2048);
    }
    $1=="SigCgt:" {c++;caught=bit($2)}
    $1=="SigBlk:" {b++;blocked=bit($2)}
    $1=="SigIgn:" {i++;ignored=bit($2)}
    END{exit !(c==1 && b==1 && i==1 && caught==1 && blocked==0 && ignored==0)}
    ' "/proc/$P/status"
}
unused() {
    for file in "$S/capture-01/frame.json" "$S/capture-01/frame.ppm"; do
        [ ! -e "$file" ] && [ ! -L "$file" ] || return 1
    done
    "$B" awk '
    /^native-presenter capture=(requested|complete|failed|closed_without_resource)/ {bad=1}
    /^native-presenter error / {bad=1}
    END{exit(bad?1:0)}' "$S/runner.log"
}
[ "$#" -eq 0 ] || fail arguments
[ -d "$S" ] && [ ! -L "$S" ] && [ "$("$B" readlink -f "$S")" = "$S" ] || fail sample
for file in "$R" "$L" "$S/launcher.sh" "$S/argv.nul" "$S/runner.log" "$S/serial.log"; do
    regular "$file" || fail file_type
done
[ "$(sha "$R")" = "$R_SHA" ] && [ "$(sha "$L")" = "$L_SHA" ] &&
    [ "$(sha "$S/launcher.sh")" = "$LAUNCHER_SHA" ] &&
    [ "$(sha "$S/argv.nul")" = "$ARGV_SHA" ] || fail pinned_inputs
same_owner && handler_ready && unused || fail live_capture_owner
configured="native-presenter capture=configured trigger=SIGUSR2 pid=$P rgba_bytes=3686400 physical_panel_observed=false performance_measurement=false"
[ "$("$B" grep -Fxc "$configured" "$S/runner.log")" = 1 ] || fail capture_configuration
"$B" awk -v marker="G01_GUEST_MARKER_WRITTEN nonce=$NONCE phase=A active=tty1 frame_claimed=false physical_panel_claimed=false" '
    {sub(/\r+$/,"")} $0==marker{n++} END{exit(n!=1)}' "$S/serial.log" || fail guest_marker
"$B" awk '
    $1=="native-presenter" && $8=="kind=resource" && $9~/^cause=(scanout|flush)$/ {
        split($3,p,"=");split($4,c,"=");split($5,r,"=");split($10,n,"=");
        if(p[2]>0 && c[2]>=p[2] && r[2]>0 && n[2]>0) found=1;
    }
    END{exit(!found)}' "$S/runner.log" || fail no_guest_resource_frame
# mkdir is the irreversible once boundary for this request, not the signal.
"$B" mkdir "$A" || fail request_already_reserved
printf 'nonce=%s\npid=%s\nstarttime=%s\nsignal=SIGUSR2\n' "$NONCE" "$P" "$START" > "$A/request.txt" || fail request_record
"$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$A/request.utc" || fail request_time
"$B" cat "/proc/$P/stat" > "$A/owner.before.stat" &&
    "$B" cat "/proc/$P/status" > "$A/owner.before.status" &&
    "$B" cat "/proc/$P/cmdline" > "$A/owner.before.cmdline" || fail owner_record
# Repeat the live identity and handler check immediately before the sole signal.
same_owner && handler_ready && unused || fail owner_changed_before_signal
kill -USR2 "$P"
status=$?
printf '%s\n' "$status" > "$A/signal-status.txt" || fail signal_status_record
"$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$A/after.utc" || fail after_time
printf 'G01_CAPTURE_SIGNAL_STATUS status=%s pid=%s nonce=%s capture_claimed=false panel_claimed=false\n' "$status" "$P" "$NONCE"
exit "$status"
