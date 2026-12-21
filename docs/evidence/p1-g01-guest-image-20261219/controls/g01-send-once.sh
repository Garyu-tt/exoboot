#!/p0/busybox sh
# G01 only. Two fixed payloads; never call from a timer or polling loop.
# Usage: sh FULL_PATH marker|refresh SEEN_BYTES SEEN_SHA SEEN_UPTIME_SECONDS ROOT_OBSERVED_EMPTY_EXCLUSIVE
# ROOT must have just read the actual guest prompt and excluded other input writers.
# No capture signal is sent here. timeout can terminate only this FIFO writer child.
set -fu
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g01-01
S=$D/sample-g01
F=$D/guest-input-01
P=1944
START=14991244
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
NONCE=35d32ade3c254a2f29d608ff6499a0e7
R=/run/p0/p1-stock-amd64v1-s35-01/runtime/bin/linux_direct16
L=/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1
K=/run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic
I=/run/p0/p1-a6a743/s30/initramfs-p1-stock-gpu-6.8.0-151.cpio.gz
R_SHA=fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b
L_SHA=de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b
ARGV_SHA=7c7b3f960646ae0d959c8f92c465cbfffece738e9a21e32b61e5819a54ad0dc5
LAUNCHER_SHA=83c808b93a75a8ebe2cdd9ae1ce86b764c16a6ff9da4aad9774adbc13bd9f5cb
MARKER_SHA=6f050d05a69acb629ed68146441893377af25ec1791dc12e4e1a8b1a3dafc4f9
REFRESH_SHA=2592de12c9f6a1b88a8d030b12fed8984e6b81804ec6f5664b3ccb0797224995
A= writer_status=null attempted=false stable=false reason=preflight_refused
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2{print $1;n++} END{exit(n!=1)}'; }
uint() { case "$1" in 0|[1-9]*) ;; *) return 1;; esac; case "$1" in *[!0-9]*) return 1;; esac; }
hex() { [ "${#1}" -eq 64 ] && case "$1" in *[!0-9a-f]*) return 1;; esac; }
owned() { m=$("$B" stat -c %a "$1") && [ "$("$B" stat -c %u "$1")" = 0 ] && [ "$((0$m & 0022))" -eq 0 ]; }
plain() { [ -f "$1" ] && [ ! -L "$1" ] && [ "$("$B" readlink -f "$1")" = "$1" ] && owned "$1"; }
regular() { plain "$1" && [ "$("$B" stat -c %h "$1")" = 1 ]; }
private() { [ -d "$1" ] && [ ! -L "$1" ] && [ "$("$B" readlink -f "$1")" = "$1" ] && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
seal() { plain "$1" && [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]; }
value() { regular "$1" && "$B" cat "$1"; }
uptime_seconds() { "$B" awk '{split($1,a,".");if(a[1]~/^[0-9]+$/)print a[1];else exit 1}' /proc/uptime; }
live() {
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    [ "$(value "$S/host-boot-id")" = "$BOOT" ] && [ "$(value "$S/runner-pid")" = "$P" ] &&
    [ "$(value "$S/start.utc")" = 2026-12-19T16:18:16Z ] || return 1
    for f in raw-status raw-status.tmp end.utc completion.json; do [ ! -e "$S/$f" ] && [ ! -L "$S/$f" ] || return 1; done
    [ "$("$B" sed 's/.*) //' "/proc/$P/stat" | "$B" awk '{print $20}')" = "$START" ] &&
    [ "$("$B" readlink "/proc/$P/exe")" = "$L" ] &&
    [ "$("$B" stat -Lc '%d:%i' "/proc/$P/exe")" = "$("$B" stat -c '%d:%i' "$L")" ] &&
    [ "$(sha "/proc/$P/exe")" = "$L_SHA" ] &&
    "$B" head -c 741 "/proc/$P/cmdline" | "$B" cmp -s - "$S/argv.nul"
}
prompt() {
    last=$("$B" tail -n 1 "$1" | "$B" tr -d '\r') || return 1
    case "$last" in 'skrillex-stock-gpu# '|"skrillex-stock-gpu# $(printf '\033[6n')") ;; *) return 1;; esac
    "$B" awk '{sub(/\r+$/,"")}
      $0=="P1GPU-DRIVER-PASS:fefe3f0326dd25d039414c1ab922d3ee"{driver++}
      $0=="P1GPU-END:fefe3f0326dd25d039414c1ab922d3ee"{done++}
      /^G01_GUEST_MARKER_REFUSED /{bad=1}
      END{exit(driver!=1 || done!=1 || bad)}' "$1"
}
marker_ack() {
    "$B" awk -v wanted="G01_GUEST_MARKER_WRITTEN nonce=$NONCE phase=A active=tty1 frame_claimed=false physical_panel_claimed=false" '
      {sub(/\r+$/,"")} $0==wanted{n++} END{exit(n!=1)}' "$1"
}
capture_request() {
    private "$S/capture-request-01" && regular "$S/capture-request-01/request.txt" &&
    regular "$S/capture-request-01/signal-status.txt" &&
    printf '0\n' | "$B" cmp -s - "$S/capture-request-01/signal-status.txt" || return 1
    [ "$(value "$S/capture-request-01/signal-status.txt")" = 0 ] &&
    printf 'nonce=%s\npid=%s\nstarttime=%s\nsignal=SIGUSR2\n' "$NONCE" "$P" "$START" |
        "$B" cmp -s - "$S/capture-request-01/request.txt" || return 1
    for f in frame.json frame.ppm; do [ ! -e "$S/capture-01/$f" ] && [ ! -L "$S/capture-01/$f" ] || return 1; done
}
receipt() {
    [ -n "$A" ] && [ -d "$A" ] || return 0
    end_up=$(uptime_seconds) || end_up=0
    printf '%s\n' "$end_up" > "$A/end.uptime" &&
    printf '%s\n' "$reason" > "$A/delivery.status" || return 1
    printf '{"schema":"g01-fixed-payload-delivery-v1","mode":"%s","boot_id":"%s","pid":1944,"starttime":14991244,"nonce":"%s","payload_bytes":%s,"payload_sha256":"%s","observed_serial_bytes":%s,"observed_serial_sha256":"%s","observed_uptime_seconds":%s,"root_attested_empty_exclusive":true,"fifo_queue_measured":false,"guest_uart_pending_measured":false,"write_attempted":%s,"writer_status":%s,"identity_after_valid":%s,"result":"%s","guest_acknowledgement_claimed":false,"capture_or_panel_claimed":false,"never_retry_attempt":true}\n' \
      "$mode" "$BOOT" "$NONCE" "$payload_bytes" "$payload_sha" "$seen" "$seen_sha" "$seen_up" "$attempted" "$writer_status" "$stable" "$reason" > "$A/delivery.json"
}
fail() { reason=$1; receipt; printf 'G01_INPUT_REFUSED %s\n' "$1" >&2; exit 2; }
[ "$#" -eq 5 ] || { printf 'usage: marker|refresh SEEN_BYTES SEEN_SHA SEEN_UPTIME_SECONDS ROOT_OBSERVED_EMPTY_EXCLUSIVE\n' >&2; exit 2; }
mode=$1 seen=$2 seen_sha=$3 seen_up=$4
[ "$5" = ROOT_OBSERVED_EMPTY_EXCLUSIVE ] || fail operator_attestation
case "$mode" in
marker) payload=$F/g01-marker-A.txt; payload_bytes=2624; payload_sha=$MARKER_SHA; attempt=$S/marker-delivery-once;;
refresh) payload=$F/g01-refresh.txt; payload_bytes=252; payload_sha=$REFRESH_SHA; attempt=$S/refresh-delivery-once;;
*) exit 2;;
esac
uint "$seen" && [ "${#seen}" -le 7 ] && [ "$seen" -gt 0 ] && [ "$seen" -le 1048576 ] &&
    hex "$seen_sha" && uint "$seen_up" && [ "${#seen_up}" -le 10 ] || fail observed_prefix_arguments
[ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] && private "$D" && private "$S" && private "$F" || fail host_or_paths
[ "$0" = "$F/g01-send-once.sh" ] && regular "$0" || fail dedicated_sealed_sender_path
[ ! -e "$attempt" ] && [ ! -L "$attempt" ] && [ ! -e "$S/acceptance-once" ] && [ ! -L "$S/acceptance-once" ] || fail previous_attempt
regular "$payload" && seal "$payload" "$payload_bytes" "$payload_sha" && [ "$payload_bytes" -le 4096 ] || fail payload
regular "$S/argv.nul" && seal "$S/argv.nul" 740 "$ARGV_SHA" &&
    regular "$S/launcher.sh" && seal "$S/launcher.sh" 19621 "$LAUNCHER_SHA" &&
    [ "$(value "$S/launcher.sha256")" = "$LAUNCHER_SHA" ] || fail launch_seals
seal "$R" 602544 "$R_SHA" && [ "$(sha "$L")" = "$L_SHA" ] && plain "$L" &&
    seal "$K" 15128968 fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be &&
    seal "$I" 3896968 59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550 &&
    regular "$S/runtime-manifest.json" && seal "$S/runtime-manifest.json" 318711 a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900 || fail input_seals
regular "$S/serial.log" && [ -p "$S/input" ] && [ ! -L "$S/input" ] &&
    [ "$("$B" readlink -f "$S/input")" = "$S/input" ] && owned "$S/input" && live || fail live_owner
now=$(uptime_seconds) || fail host_uptime
[ "$now" -ge "$seen_up" ] && [ "$((now-seen_up))" -le 60 ] &&
    [ "$("$B" stat -c %s "$S/serial.log")" = "$seen" ] && [ "$(sha "$S/serial.log")" = "$seen_sha" ] &&
    prompt "$S/serial.log" || fail fresh_actual_prompt
if [ "$mode" = marker ]; then
    [ ! -e "$S/refresh-delivery-once" ] && [ ! -L "$S/refresh-delivery-once" ] &&
    [ ! -e "$S/capture-request-01" ] && [ ! -L "$S/capture-request-01" ] || fail premature_or_previous_phase
    "$B" grep -Fq "$NONCE" "$S/serial.log"; [ "$?" -eq 1 ] || fail nonce_not_fresh
else
    M=$S/marker-delivery-once
    private "$M" && [ "$(value "$M/delivery.status")" = writer_completed_identity_stable ] &&
        [ "$(value "$M/writer.status")" = 0 ] && [ "$(value "$M/sender.sha256")" = "$(sha "$0")" ] &&
        regular "$M/payload.bin" && seal "$M/payload.bin" 2624 "$MARKER_SHA" &&
        marker_ack "$S/serial.log" && capture_request || fail marker_or_capture_prerequisite
    old_seen=$(value "$M/serial.before.bytes") || fail marker_record
    uint "$old_seen" && [ "${#old_seen}" -le 7 ] && [ "$seen" -gt "$old_seen" ] || fail no_new_prompt_after_marker
    "$B" grep -Fq "G01-REFRESH:$NONCE" "$S/serial.log"; [ "$?" -eq 1 ] || fail refresh_already_seen
fi
# This exclusive directory is never removed, even if a later check/write fails.
"$B" mkdir -m 700 "$attempt" || fail attempt_reserved
A=$attempt
printf '%s\n' "$seen" > "$A/serial.before.bytes" &&
printf '%s\n' "$seen_sha" > "$A/serial.before.sha256" &&
printf '%s\n' "$seen_up" > "$A/operator-observed.uptime" || fail observation_record
sha "$0" > "$A/sender.sha256" || fail sender_seal
"$B" head -c "$seen" "$S/serial.log" > "$A/serial.before" &&
    seal "$A/serial.before" "$seen" "$seen_sha" && "$B" cp "$payload" "$A/payload.bin" &&
    regular "$A/payload.bin" && seal "$A/payload.bin" "$payload_bytes" "$payload_sha" || fail copied_seals
fifo_inode=$("$B" stat -c '%d:%i' "$S/input") && serial_inode=$("$B" stat -c '%d:%i' "$S/serial.log") || fail descriptor_identity
[ "$("$B" stat -Lc '%d:%i' "/proc/$P/fd/0")" = "$fifo_inode" ] &&
    [ "$("$B" stat -Lc '%d:%i' "/proc/$P/fd/1")" = "$serial_inode" ] || fail runner_descriptors
runtime_inode=$("$B" stat -c '%d:%i' "$R") || fail runtime_inode
dev=${runtime_inode%:*}; ino=${runtime_inode#*:}
map_dev=$(printf '%02x:%02x' "$(( ((dev >> 8) & 4095) | ((dev >> 32) & 4294963200) ))" "$(( (dev & 255) | ((dev >> 12) & 4294967040) ))")
"$B" awk -v path="$R" -v dev="$map_dev" -v ino="$ino" '
  {bytes+=length($0)+1;if(bytes>1048576){bad=1;exit}}
  $6==path{if(NF!=6 || $4!=dev || ("i:"$5)!=("i:"ino))bad=1;if(index($2,"x"))x=1;print}
  END{exit(bad || !x)}' "/proc/$P/maps" > "$A/runtime-maps.before" || fail executable_runtime_mapping
"$B" cat "/proc/$P/stat" > "$A/owner.before.stat" && "$B" head -c 741 "/proc/$P/cmdline" > "$A/owner.before.cmdline" || fail owner_record
printf '%s  %s\n' "$R_SHA" "$R" "$L_SHA" "$L" \
    fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be "$K" \
    59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550 "$I" \
    "$LAUNCHER_SHA" "$S/launcher.sh" "$ARGV_SHA" "$S/argv.nul" \
    a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900 "$S/runtime-manifest.json" > "$A/inputs.sha256" || fail input_record
if [ "$mode" = refresh ]; then "$B" cp "$S/capture-request-01/request.txt" "$A/capture-request.txt" && "$B" cp "$S/capture-request-01/signal-status.txt" "$A/capture-signal-status.txt" || fail capture_record; fi
live && [ "$("$B" stat -c %s "$S/serial.log")" = "$seen" ] && [ "$(sha "$S/serial.log")" = "$seen_sha" ] || fail changed_before_writer
export B S A P START BOOT R L R_SHA L_SHA ARGV_SHA seen seen_sha seen_up fifo_inode serial_inode runtime_inode map_dev ino payload_bytes payload_sha mode
# Opening the FIFO is inside timeout. No sleep, retry, capture signal or other input.
"$B" timeout -s TERM -k 1 5 "$B" sh -c '
  set -fu
  live_child() {
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    [ "$("$B" sed "s/.*) //" "/proc/$P/stat" | "$B" awk "{print \$20}")" = "$START" ] &&
    [ "$("$B" readlink "/proc/$P/exe")" = "$L" ] &&
    [ "$("$B" stat -Lc "%d:%i" "/proc/$P/exe")" = "$("$B" stat -c "%d:%i" "$L")" ] || return 1
    for f in raw-status raw-status.tmp end.utc completion.json; do [ ! -e "$S/$f" ] && [ ! -L "$S/$f" ] || return 1; done
    "$B" head -c 741 "/proc/$P/cmdline" | "$B" cmp -s - "$S/argv.nul" || return 1
    [ "$("$B" stat -c "%d:%i" "$R")" = "$runtime_inode" ] &&
    [ "$("$B" stat -c "%d:%i" "$S/input")" = "$fifo_inode" ] &&
    [ "$("$B" stat -Lc "%d:%i" "/proc/$P/fd/0")" = "$fifo_inode" ] &&
    [ "$("$B" stat -c "%d:%i" "$S/serial.log")" = "$serial_inode" ] &&
    [ "$("$B" stat -Lc "%d:%i" "/proc/$P/fd/1")" = "$serial_inode" ]
  }
  live_child || exit 70
  exec 3>"$S/input" || exit 71
  [ "$("$B" stat -Lc "%d:%i" "/proc/$$/fd/3")" = "$fifo_inode" ] || exit 72
  "$B" sha256sum -c "$A/inputs.sha256" > "$A/inputs.prewrite.stdout" 2> "$A/inputs.prewrite.stderr" || exit 73
  "$B" awk -v path="$R" "{bytes+=length(\$0)+1;if(bytes>1048576)exit 2;if(\$6==path)print}" "/proc/$P/maps" > "$A/runtime-maps.prewrite" || exit 73
  "$B" cmp -s "$A/runtime-maps.before" "$A/runtime-maps.prewrite" || exit 73
  [ "$("$B" stat -c %s "$A/payload.bin")" = "$payload_bytes" ] &&
  [ "$("$B" sha256sum "$A/payload.bin" | "$B" cut -d " " -f 1)" = "$payload_sha" ] || exit 74
  [ "$("$B" stat -c %s "$S/serial.log")" = "$seen" ] &&
  [ "$("$B" sha256sum "$S/serial.log" | "$B" cut -d " " -f 1)" = "$seen_sha" ] || exit 75
  now=$("$B" cut -d . -f 1 /proc/uptime) || exit 76
  [ "$now" -ge "$seen_up" ] && [ "$((now-seen_up))" -le 60 ] && live_child || exit 76
  if [ "$mode" = refresh ]; then
    "$B" cmp -s "$A/capture-request.txt" "$S/capture-request-01/request.txt" &&
    "$B" cmp -s "$A/capture-signal-status.txt" "$S/capture-request-01/signal-status.txt" || exit 77
    for f in frame.json frame.ppm; do [ ! -e "$S/capture-01/$f" ] && [ ! -L "$S/capture-01/$f" ] || exit 77; done
  fi
  printf "write_attempted=true payload_bytes=%s payload_sha256=%s\n" "$payload_bytes" "$payload_sha" > "$A/write-attempted" || exit 78
  exec "$B" cat "$A/payload.bin" >&3
' g01-fixed-writer > "$A/writer.stdout" 2> "$A/writer.stderr"
writer_status=$?
printf '%s\n' "$writer_status" > "$A/writer.status" || fail writer_status_record
[ ! -e "$A/write-attempted" ] || attempted=true
if live && [ "$("$B" stat -c '%d:%i' "$S/input")" = "$fifo_inode" ] &&
    [ "$(sha "$R")" = "$R_SHA" ] && [ "$(sha "$L")" = "$L_SHA" ]; then stable=true; fi
after_bytes=$("$B" stat -c %s "$S/serial.log") || after_bytes=0
if uint "$after_bytes" && [ "${#after_bytes}" -le 7 ] && [ "$after_bytes" -le 1048576 ]; then
    "$B" head -c "$after_bytes" "$S/serial.log" > "$A/serial.after"
    sha "$A/serial.after" > "$A/serial.after.sha256"
fi
reason=delivery_uncertain_do_not_retry
if [ "$writer_status" -eq 0 ] && [ "$attempted" = true ] && [ "$stable" = true ]; then reason=writer_completed_identity_stable; fi
receipt || { printf 'G01_INPUT_RECEIPT_FAILED do_not_retry record=%s\n' "$A" >&2; exit 3; }
printf 'G01_INPUT_DELIVERY mode=%s status=%s result=%s record=%s guest_acknowledgement_claimed=false\n' "$mode" "$writer_status" "$reason" "$A"
[ "$reason" = writer_completed_identity_stable ]
