#!/p0/busybox sh
# G01 only. Invoke separately at freshly observed prompts; never poll or replay.
# stage SEEN_BYTES SEEN_SHA SEEN_UPTIME ROOT_OBSERVED_EMPTY_EXCLUSIVE_CAPTURE_PRESERVED
set -fu
B=/p0/busybox
OLD=/run/p0/p1-stock-gpu-g01-01/guest-input-01/g01-send-once.sh
OLD_SHA=1a076bac4f4b61022ccde54526d442ff2a0071ffb9f06b9d8d28aac698491564
[ -f "$OLD" ] && [ ! -L "$OLD" ] && [ "$("$B" readlink -f "$OLD")" = "$OLD" ] &&
[ "$("$B" sha256sum "$OLD" | "$B" cut -d ' ' -f 1)" = "$OLD_SHA" ] || exit 2
# Only frozen definitions (no main code) and the already reviewed writer body.
DEFS=$("$B" sed -n '1,60p' "$OLD") && WRITER=$("$B" sed -n '151,176p;182,183p' "$OLD") || exit 2
[ "$("$B" sha256sum "$OLD" | "$B" cut -d ' ' -f 1)" = "$OLD_SHA" ] || exit 2
eval "$DEFS" || exit 2
unset DEFS
export LC_ALL=C
F=$D/guest-shell-01
M=$S/marker-delivery-once
INPUT_SHA=07c1a1dbae0f182876dd8939741c50168fad85695b78e86be775a796ef45e74c
fail() { printf 'G01_SHELL_INPUT_REFUSED %s do_not_replay_reserved_attempt\n' "$1" >&2; exit 2; }
shell_prompt() {
  last=$("$B" tail -n 1 "$S/serial.log" | "$B" tr -d '\r') || return 1
  case "$last" in "$wanted"|"$wanted$(printf '\033[6n')") ;; *) return 1;; esac
  "$B" awk '{sub(/\r+$/,"")}
    /^G01_GUEST_MARKER_REFUSED |^G01_VT_SHELL_REFUSED |^G01_VT_SHELL_RETURNED /{bad=1}
    END{exit(bad)}' "$S/serial.log"
}
previous() {
  Q=$S/shell-$1-once
  private "$Q" && [ "$(value "$Q/delivery.status")" = delivered_owner_stable ] &&
  [ "$(value "$Q/writer.status")" = 0 ] && [ "$(value "$Q/sender.sha256")" = "$SELF_SHA" ] &&
  [ "$(value "$Q/stage.txt")" = "$1" ] && regular "$Q/payload.bin" &&
  [ "$(sha "$Q/payload.bin")" = "$2" ] || return 1
  before=$(value "$Q/serial.before.bytes") && uint "$before" && [ "$seen" -gt "$before" ]
}
[ "$#" -eq 5 ] && [ "$5" = ROOT_OBSERVED_EMPTY_EXCLUSIVE_CAPTURE_PRESERVED ] || fail arguments
stage=$1 seen=$2 seen_sha=$3 seen_up=$4
uint "$seen" && [ "${#seen}" -le 7 ] && [ "$seen" -gt 0 ] && [ "$seen" -le 1048576 ] && uint "$seen_up" && [ "${#seen_up}" -le 10 ] && [ "${#seen_sha}" -eq 64 ] || fail observed_prefix
case "$seen_sha" in *[!0-9a-f]*) fail observed_sha;; esac
case "$stage" in
  start) file=01-start.txt; size=324; pin=ad60b39c73152fb6ce1d4283310f7c812da4bb509bb513482f14e2ecc00b31c3; wanted='skrillex-stock-gpu# ';;
  probe) file=02-probe.txt; size=59; pin=2a32a8ae97cfeb4233b7daf0dd6c49905100965ae26f825a8ccab218f2fd446f; wanted='G01-VT-SERIAL# ';;
  exit) file=03-exit.txt; size=5; pin=9577a8bfed904bd55390ba203f1a233be1981b36fa945537eb3be5b2446de031; wanted='G01-VT-SERIAL# ';;
  *) fail stage;;
esac
[ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] && private "$D" && private "$S" && private "$F" && private "$M" && regular "$OLD" || fail host_paths
[ "$0" = "$F/g01-shell-send-once.sh" ] && regular "$0" || fail dedicated_sender
SELF_SHA=$(sha "$0") || fail sender_hash
A=$S/shell-$stage-once
[ ! -e "$A" ] && [ ! -L "$A" ] || fail previous_attempt
regular "$F/$file" && [ "$("$B" stat -c %s "$F/$file")" = "$size" ] && [ "$(sha "$F/$file")" = "$pin" ] || fail payload
regular "$S/argv.nul" && [ "$("$B" stat -c %s "$S/argv.nul")" = 740 ] && [ "$(sha "$S/argv.nul")" = "$ARGV_SHA" ] || fail argv
[ "$(value "$M/delivery.status")" = writer_completed_identity_stable ] && [ "$(value "$M/writer.status")" = 0 ] &&
[ "$(value "$M/sender.sha256")" = 1a076bac4f4b61022ccde54526d442ff2a0071ffb9f06b9d8d28aac698491564 ] &&
regular "$M/inputs.sha256" && [ "$("$B" stat -c %s "$M/inputs.sha256")" = 840 ] && [ "$(sha "$M/inputs.sha256")" = "$INPUT_SHA" ] || fail marker_receipt
while read -r hash path; do plain "$path" || fail original_input_path; done < "$M/inputs.sha256"
regular "$S/serial.log" && regular "$S/runner.log" && [ -p "$S/input" ] && [ ! -L "$S/input" ] && [ "$("$B" readlink -f "$S/input")" = "$S/input" ] && live || fail owner
now=$("$B" cut -d . -f 1 /proc/uptime) || fail uptime
[ "$now" -ge "$seen_up" ] && [ "$((now-seen_up))" -le 60 ] && [ "$("$B" stat -c %s "$S/serial.log")" = "$seen" ] && [ "$(sha "$S/serial.log")" = "$seen_sha" ] && shell_prompt || fail fresh_prompt
"$B" awk -v ack="G01_GUEST_MARKER_WRITTEN nonce=$NONCE phase=A active=tty1 frame_claimed=false physical_panel_claimed=false" '
  {sub(/\r+$/,"")} $0==ack{a++}
  $0=="P1GPU-DRIVER-PASS:fefe3f0326dd25d039414c1ab922d3ee"{d++}
  $0=="P1GPU-END:fefe3f0326dd25d039414c1ab922d3ee"{e++} END{exit(a!=1 || d!=1 || e!=1)}' "$S/serial.log" || fail guest_marker_ack
private "$S/capture-request-01" && regular "$S/capture-request-01/request.txt" && regular "$S/capture-request-01/signal-status.txt" || fail capture_request
printf 'nonce=%s\npid=%s\nstarttime=%s\nsignal=SIGUSR2\n' "$NONCE" "$P" "$START" | "$B" cmp -s - "$S/capture-request-01/request.txt" || fail capture_identity
printf '0\n' | "$B" cmp -s - "$S/capture-request-01/signal-status.txt" || fail capture_signal
regular "$S/capture-01/frame.json" && regular "$S/capture-01/frame.ppm" && [ -s "$S/capture-01/frame.json" ] && [ -s "$S/capture-01/frame.ppm" ] || fail capture_files
"$B" awk '/^native-presenter error /{bad=1} $1=="native-presenter" && $2=="capture=complete" {n++;split($4,r,"=");split($5,p,"=");split($6,c,"=");if(r[2]>0 && p[2]>0 && c[2]>=p[2])ok++} END{exit(bad || n!=1 || ok!=1)}' "$S/runner.log" || fail nonzero_capture
case "$stage" in
  start) for x in probe exit; do [ ! -e "$S/shell-$x-once" ] && [ ! -L "$S/shell-$x-once" ] || fail phase_order; done;;
  probe) previous start ad60b39c73152fb6ce1d4283310f7c812da4bb509bb513482f14e2ecc00b31c3 && [ ! -e "$S/shell-exit-once" ] && [ ! -L "$S/shell-exit-once" ] || fail start_delivery;;
  exit) previous probe 2a32a8ae97cfeb4233b7daf0dd6c49905100965ae26f825a8ccab218f2fd446f || fail probe_delivery
    "$B" tail -c +$((before+1)) "$S/serial.log" | "$B" awk '{sub(/\r+$/,"")} $0=="Linux 6.8.0-151-generic x86_64"{u++} /^uid=0\(root\) gid=0\(root\)( |$)/{i++} $0=="/dev/ttyS0"{t++} END{exit(u!=1 || i!=1 || t!=1)}' || fail probe_outputs;;
esac
# An existing directory is never removed, even on timeout or known prewrite failure.
"$B" mkdir -m 700 "$A" || fail once_reservation
printf '%s\n' "$stage" > "$A/stage.txt" && printf '%s\n' "$SELF_SHA" > "$A/sender.sha256" && printf '%s\n' "$seen" > "$A/serial.before.bytes" && printf '%s\n' "$seen_sha" > "$A/serial.before.sha256" && printf '%s\n' "$seen_up" > "$A/observed.uptime" || fail records
"$B" cp "$F/$file" "$A/payload.bin" && "$B" cp "$M/inputs.sha256" "$A/inputs.sha256" && "$B" head -c "$seen" "$S/serial.log" > "$A/serial.before" && [ "$(sha "$A/serial.before")" = "$seen_sha" ] || fail snapshot
"$B" cat "/proc/$P/stat" > "$A/owner.before.stat" && "$B" head -c 741 "/proc/$P/cmdline" > "$A/owner.before.cmdline" || fail owner_record
fifo_inode=$("$B" stat -c '%d:%i' "$S/input") && serial_inode=$("$B" stat -c '%d:%i' "$S/serial.log") && runtime_inode=$("$B" stat -c '%d:%i' "$R") || fail inodes
dev=${runtime_inode%:*}; ino=${runtime_inode#*:}; map_dev=$(printf '%02x:%02x' "$(( ((dev>>8)&4095)|((dev>>32)&4294963200) ))" "$(( (dev&255)|((dev>>12)&4294967040) ))")
"$B" awk -v p="$R" -v d="$map_dev" -v i="$ino" '{b+=length($0)+1;if(b>1048576){bad=1;exit}} $6==p{if(NF!=6 || $4!=d || ("i:"$5)!=("i:"i))bad=1;if(index($2,"x"))x=1;print} END{exit(bad || !x)}' "/proc/$P/maps" > "$A/runtime-maps.before" || fail runtime_mapping
mode=$stage payload_bytes=$size payload_sha=$pin
export B S A P START BOOT R L R_SHA L_SHA ARGV_SHA seen seen_sha seen_up fifo_inode serial_inode runtime_inode map_dev ino payload_bytes payload_sha mode
printf '%s\n' "$WRITER" > "$A/writer.sh" && [ "$(sha "$A/inputs.sha256")" = "$INPUT_SHA" ] || fail writer_record
"$B" timeout -s TERM -k 1 5 "$B" sh "$A/writer.sh" > "$A/writer.stdout" 2> "$A/writer.stderr"
rc=$?
printf '%s\n' "$rc" > "$A/writer.status" || fail writer_status_record
result=uncertain_do_not_retry
if [ "$rc" -eq 0 ] && regular "$A/write-attempted" && live; then result=delivered_owner_stable; fi
"$B" head -c 1048576 "$S/serial.log" > "$A/serial.after-prefix" && sha "$A/serial.after-prefix" > "$A/serial.after-prefix.sha256" || fail postwrite_record
printf '%s\n' "$result" > "$A/delivery.status" && printf 'stage=%s writer_status=%s result=%s fifo_queue_measured=false guest_uart_pending_measured=false capture_preserved_attested_by_root=true guest_execution_claimed=false panel_claimed=false\n' "$stage" "$rc" "$result" > "$A/receipt.txt" || fail receipt
printf 'G01_SHELL_INPUT stage=%s result=%s writer_status=%s record=%s\n' "$stage" "$result" "$rc" "$A"
[ "$result" = delivered_owner_stable ]
