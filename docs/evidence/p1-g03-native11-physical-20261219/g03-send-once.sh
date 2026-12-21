#!/p0/busybox sh
# G03 host sender; immutable G02 guest payload/nonce/markers, never invoked from a polling loop.
# Requires a fresh observed actual guest prompt and an exclusive operator.
set -fu
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g03-01
S=$D/sample-g03
F=$D/guest-controls-01
P=24731
START=16894479
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
NONCE=07bb8ffa632a4356a37262f90aea9920
R=/run/p0/p1-native11-physical-01/linux_direct16
I=/run/p0/p1-stock-gpu-g02-01/initrd.cpio
L=/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1
fail() { printf 'G03_INPUT_REFUSED %s\n' "$1" >&2; exit 2; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2{print $1;n++}END{exit(n!=1)}'; }
uint() { case "$1" in ''|*[!0-9]*) return 1;; *) return 0;; esac; }
private() { [ -d "$1" ] && [ ! -L "$1" ] && [ "$("$B" readlink -f "$1")" = "$1" ] && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
up() { "$B" cut -d . -f 1 /proc/uptime; }
live() {
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    [ "$("$B" cat "$S/host-boot-id")" = "$BOOT" ] &&
    [ "$("$B" cat "$S/runner-pid")" = "$P" ] &&
    [ "$("$B" cat "$S/start.utc")" = 2026-12-19T21:35:29Z ] &&
    [ "$("$B" sed 's/.*) //' "/proc/$P/stat" | "$B" awk '{print $20}')" = "$START" ] &&
    [ "$("$B" readlink "/proc/$P/exe")" = "$L" ] || return 1
    for f in raw-status raw-status.tmp end.utc completion.json; do
        [ ! -e "$S/$f" ] && [ ! -L "$S/$f" ] || return 1
    done
    "$B" cmp -s "$S/argv.nul" "/proc/$P/cmdline" &&
    [ "$("$B" stat -Lc '%d:%i' "/proc/$P/fd/0")" = "$("$B" stat -c '%d:%i' "$S/input")" ] &&
    [ "$("$B" stat -Lc '%d:%i' "/proc/$P/fd/1")" = "$("$B" stat -c '%d:%i' "$S/serial.log")" ]
}
prompt() {
    last=$("$B" tail -n 1 "$S/serial.log" | "$B" tr -d '\r') || return 1
    case "$last" in 'skrillex-stock-gpu# '| "skrillex-stock-gpu# $(printf '\033[6n')") ;; *) return 1;; esac
    "$B" awk '{sub(/\r+$/,"")}
      $0=="P1GPU-DRIVER-PASS:fefe3f0326dd25d039414c1ab922d3ee"{driver++}
      $0=="P1GPU-END:fefe3f0326dd25d039414c1ab922d3ee"{done++}
      END{exit(driver!=1 || done!=1)}' "$S/serial.log"
}
[ "$#" = 5 ] || fail arguments
phase=$1 seen=$2 expected=$3 observed=$4
[ "$5" = ROOT_OBSERVED_EMPTY_EXCLUSIVE ] || fail operator_attestation
uint "$seen" && [ "$seen" -le 1048576 ] && [ "$seen" -gt 0 ] && uint "$observed" &&
    [ "${#expected}" = 64 ] || fail observation_arguments
case "$expected" in *[!0-9a-f]*) fail observation_hash;; esac
[ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] && private "$D" && private "$S" && private "$F" || fail host_paths
[ -p "$S/input" ] && [ ! -L "$S/input" ] && [ -f "$S/serial.log" ] && [ ! -L "$S/serial.log" ] && live || fail live_owner
[ "$(sha "$R")" = 998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5 ] &&
[ "$(sha "$I")" = 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 ] &&
[ "$(sha "$S/launcher.sh")" = e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463 ] || fail input_seals
fresh() {
    now=$(up) && uint "$now" && [ "$now" -ge "$observed" ] && [ "$((now-observed))" -le 60 ] &&
    [ "$("$B" stat -c %s "$S/serial.log")" = "$seen" ] &&
    [ "$(sha "$S/serial.log")" = "$expected" ] && prompt
}
fresh || fail fresh_prompt
ack() { "$B" awk -v wanted="$1" '{sub(/\r+$/,"");if(index($0,wanted)==1)n++}END{exit(n<1)}' "$S/serial.log"; }
case "$phase" in
readiness)
    payload="/bin/busybox sh /p1/diag-g02/readiness.sh $NONCE"
    ;;
marker)
    [ ! -e "$S/xorg-start-delivery-once" ] || fail graphical_phase
    payload="/bin/busybox sh /p1/diag-g02/marker.sh $NONCE A"
    ;;
xorg-start)
    ack "G02_GUEST_READINESS_COMPLETE nonce=$NONCE records=/run/p1-g02-original-xorg-01 server_started=false frame_claimed=false original_root_writable=false" || fail readiness_not_confirmed
    payload="/bin/busybox sh /p1/diag-g02/xorg.sh start $NONCE"
    ;;
status)
    ack "G02_XORG_START_DISPATCHED nonce=$NONCE" || fail start_not_confirmed
    payload="Q=/run/p1-g02-original-xorg-01/root/run/g02-x11-01; echo G02_STATUS_BEGIN; /bin/busybox cat \"\$Q/display.txt\" \"\$Q/Xorg.exit\" 2>/dev/null; /bin/busybox tail -n 30 \"\$Q/Xorg.log\" \"\$Q/Xorg.stderr\" 2>/dev/null; if [ -s \"\$Q/display.txt\" ] && [ ! -e \"\$Q/Xorg.exit\" ] && [ -r \"/proc/\$(/bin/busybox cat \"\$Q/Xorg.pid\")/stat\" ]; then printf 'G02_STATUS_%s nonce=%s\\n' READY $NONCE; fi; echo G02_STATUS_END"
    ;;
clients)
    ack "G02_STATUS_READY nonce=$NONCE" || fail display_not_confirmed
    payload="/bin/busybox sh /p1/diag-g02/xorg.sh clients $NONCE"
    ;;
*) fail phase;;
esac
A=$S/$phase-delivery-once
[ "$phase" != status ] || A=$S/status-delivery-$seen
"$B" mkdir -m 700 "$A" || fail attempt_exists
printf '%s\n' "$payload" > "$A/payload.txt" || fail payload_record
[ "$("$B" stat -c %s "$A/payload.txt")" -le 1024 ] || fail payload_limit
printf 'pid=%s\nstarttime=%s\nserial_bytes=%s\nserial_sha=%s\nobserved_uptime=%s\n' "$P" "$START" "$seen" "$expected" "$observed" > "$A/intent.txt"
"$B" cp "$S/serial.log" "$A/serial.before" && [ "$(sha "$A/serial.before")" = "$expected" ] || fail copy_changed
fresh && live || fail changed_before_writer
# No retry. Only the bounded FIFO writer receives a timeout signal.
printf 'attempted=true\n' > "$A/write-attempted"
"$B" timeout -s TERM -k 1 5 "$B" sh -c '
    B=$1; S=$2; P=$3; START=$4; A=$5; BOOT=$6
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    [ "$("$B" sed "s/.*) //" "/proc/$P/stat" | "$B" awk "{print \$20}")" = "$START" ] &&
    [ ! -e "$S/raw-status" ] && [ ! -e "$S/end.utc" ] &&
    "$B" cmp -s "$S/argv.nul" "/proc/$P/cmdline" || exit 70
    exec 3>"$S/input" || exit 71
    [ "$("$B" stat -Lc "%d:%i" "/proc/$$/fd/3")" = "$("$B" stat -Lc "%d:%i" "/proc/$P/fd/0")" ] || exit 72
    exec "$B" cat "$A/payload.txt" >&3
' g02-writer "$B" "$S" "$P" "$START" "$A" "$BOOT" > "$A/writer.stdout" 2> "$A/writer.stderr"
rc=$?
printf '%s\n' "$rc" > "$A/writer.status"
stable=false
if live; then stable=true; fi
printf 'G03_INPUT_DELIVERY phase=%s status=%s identity_stable=%s guest_acknowledgement_claimed=false never_retry_attempt=true record=%s\n' "$phase" "$rc" "$stable" "$A" | "$B" tee "$A/delivery.txt"
[ "$rc" = 0 ] && [ "$stable" = true ]
