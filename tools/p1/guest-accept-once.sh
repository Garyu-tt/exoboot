#!/p0/busybox sh
# One RAM-host delivery attempt. Never run before the operator sees the guest prompt.
# v2 preserves that exact observed prefix while allowing later append-only UART text.
# The shared acceptance-once directory prevents retries through either helper version.
# Usage: sh guest-accept-once-v2.sh SAMPLE_DIR RUNTIME EXPECTED_SHA256 NONCE_HEX32 OBSERVED_BYTES
# P0_ACCEPT_BUSYBOX may name a local BusyBox for synthetic transport tests.
# P0_ACCEPT_PROMPT selects the observed diagnostic or original Alpine shell prompt.
set -fu
umask 077
B=${P0_ACCEPT_BUSYBOX:-/p0/busybox}
p0_prompt=${P0_ACCEPT_PROMPT:-'skrillex-p1# '}
case "$p0_prompt" in 'skrillex-p1# '|'skrillex-alpine# ') ;; *) exit 2;; esac
[ "$#" -eq 5 ] || { printf '%s\n' 'usage: SAMPLE_DIR RUNTIME EXPECTED_SHA256 NONCE_HEX32 OBSERVED_BYTES' >&2; exit 2; }
p0_sample=$1 p0_runtime=$2 p0_sha=$3 p0_nonce=$4 p0_seen=$5
case "$p0_sample:$p0_runtime" in *[!A-Za-z0-9_./:-]*) exit 2;; esac
case "$p0_sample" in /*/sample-[0-9]*) ;; *) exit 2;; esac
p0_sample_id=${p0_sample##*/sample-}
case "$p0_sample_id" in *[!0-9]*|'') exit 2;; esac
case "$p0_runtime" in /*) ;; *) exit 2;; esac
case "$p0_sha" in *[!0-9a-f]*|'') exit 2;; esac
case "$p0_nonce" in *[!0-9a-f]*|'') exit 2;; esac
case "$p0_seen" in *[!0-9]*|'') exit 2;; esac
case "$p0_seen" in 0[0-9]*) exit 2;; esac
[ "${#p0_sha}" -eq 64 ] && [ "${#p0_nonce}" -eq 32 ] || exit 2
[ "$p0_seen" -ge 13 ] && [ "$p0_seen" -le 16777216 ] || exit 2
[ "$p0_sample" = "$("$B" readlink -f "$p0_sample")" ] || exit 2
[ "$p0_runtime" = "$("$B" readlink -f "$p0_runtime")" ] || exit 2
[ -f "$p0_sample/serial.log" ] && [ ! -L "$p0_sample/serial.log" ] || exit 2
[ -f "$p0_sample/runner-pid" ] && [ ! -L "$p0_sample/runner-pid" ] || exit 2
[ -p "$p0_sample/input" ] && [ ! -L "$p0_sample/input" ] || exit 2
[ ! -e "$p0_sample/raw-status" ] && [ ! -L "$p0_sample/raw-status" ] || exit 2
p0_pid=$("$B" cat "$p0_sample/runner-pid")
case "$p0_pid" in *[!0-9]*|'') exit 2;; esac
[ "$p0_pid" -gt 1 ] || exit 2
p0_attempt=$p0_sample/acceptance-once
# The directory is deliberately never removed: uncertain writes must not be retried.
"$B" mkdir "$p0_attempt" || exit 2
p0_started=$("$B" cat /proc/uptime)
p0_boot=$("$B" cat /proc/sys/kernel/random/boot_id)
p0_inode=$("$B" stat -c '%d:%i' "$p0_sample/input")
p0_serial_inode=$("$B" stat -c '%d:%i' "$p0_sample/serial.log")
p0_start=$([ -r "/proc/$p0_pid/stat" ] && "$B" sed 's/.*) //' "/proc/$p0_pid/stat" | "$B" awk '{print $20}')
p0_writer_status=null p0_before_sha='' p0_after_bytes=0 p0_after_sha='' p0_command_sha=''
p0_identity_after=false p0_attempted=false p0_reason=preflight_refused
p0_prewrite_bytes=0 p0_prewrite_sha='' p0_prewrite_validated=false
p0_receipt() {
    printf '{\n  "schema":"p0-guest-input-delivery-v2",\n  "sample_dir":"%s",\n  "runtime":"%s",\n  "runtime_sha256":"%s",\n  "runner_pid":%s,\n  "runner_starttime":"%s",\n  "host_boot_id":"%s",\n  "fifo_device_inode":"%s",\n  "serial_device_inode":"%s",\n  "nonce":"%s",\n  "observed_prompt_bytes":%s,\n  "serial_before_sha256":"%s",\n  "serial_prewrite_bytes":%s,\n  "serial_prewrite_sha256":"%s",\n  "serial_prewrite_validated":%s,\n  "command_sha256":"%s",\n  "write_attempted":%s,\n  "writer_status":%s,\n  "writer_timeout_seconds":3,\n  "identity_after_valid":%s,\n  "serial_after_bytes":%s,\n  "serial_after_sha256":"%s",\n  "result":"%s",\n  "guest_acknowledgement_claimed":false,\n  "qualification":"FIFO writer success is delivery evidence only. before.serial pins the operator-observed prompt prefix; prewrite.serial pins the full bounded UART prefix captured inside the timed child before writing. Later UART append is permitted. A complete later nonce/architecture/kernel/arithmetic/prompt response must be assessed separately; never retry this sample after an uncertain attempt."\n}\n' \
      "$p0_sample" "$p0_runtime" "$p0_sha" "$p0_pid" "$p0_start" "$p0_boot" "$p0_inode" "$p0_serial_inode" "$p0_nonce" "$p0_seen" "$p0_before_sha" "$p0_prewrite_bytes" "$p0_prewrite_sha" "$p0_prewrite_validated" "$p0_command_sha" "$p0_attempted" "$p0_writer_status" "$p0_identity_after" "$p0_after_bytes" "$p0_after_sha" "$p0_reason" > "$p0_attempt/delivery.json"
    printf '%s\n' "$p0_started" > "$p0_attempt/start.uptime"
    "$B" cat /proc/uptime > "$p0_attempt/end.uptime"
}
p0_identity() {
    [ ! -e "$p0_sample/raw-status" ] && [ ! -L "$p0_sample/raw-status" ] || return 1
    [ -p "$p0_sample/input" ] && [ ! -L "$p0_sample/input" ] || return 1
    [ "$("$B" cat "$p0_sample/runner-pid")" = "$p0_pid" ] || return 1
    kill -0 "$p0_pid" 2>/dev/null || return 1
    [ "$("$B" readlink "/proc/$p0_pid/exe")" = "$p0_runtime" ] || return 1
    [ "$("$B" sed 's/.*) //' "/proc/$p0_pid/stat" | "$B" awk '{print $20}')" = "$p0_start" ] || return 1
    [ "$("$B" stat -c '%d:%i' "$p0_sample/input")" = "$p0_inode" ] || return 1
    [ "$("$B" stat -Lc '%d:%i' "/proc/$p0_pid/fd/0")" = "$p0_inode" ] || return 1
    [ "$("$B" stat -c '%d:%i' "$p0_sample/serial.log")" = "$p0_serial_inode" ] || return 1
    [ "$("$B" stat -Lc '%d:%i' "/proc/$p0_pid/fd/1")" = "$p0_serial_inode" ] || return 1
    [ "$("$B" sha256sum "$p0_runtime" | "$B" awk '{print $1}')" = "$p0_sha" ] || return 1
    [ "$("$B" sha256sum "/proc/$p0_pid/exe" | "$B" awk '{print $1}')" = "$p0_sha" ] || return 1
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$p0_boot" ] || return 1
    "$B" tr '\000' '\n' < "/proc/$p0_pid/cmdline" | "$B" grep -qx -- '--serial-stdin'
}
p0_serial_size_valid() {
    p0_size=$("$B" stat -c '%s' "$p0_sample/serial.log") || return 1
    case "$p0_size" in *[!0-9]*|'') return 1;; esac
    [ "$p0_size" -ge "$p0_seen" ] && [ "$p0_size" -le 16777216 ]
}
if ! p0_identity || [ -z "$p0_start" ] || [ -z "$p0_inode" ] || [ -z "$p0_serial_inode" ] ||
   ! p0_serial_size_valid; then
    p0_receipt; exit 3
fi
"$B" head -c "$p0_seen" "$p0_sample/serial.log" > "$p0_attempt/before.serial"
if [ "$("$B" stat -c '%s' "$p0_attempt/before.serial")" != "$p0_seen" ] ||
   [ "$("$B" tail -n 1 "$p0_attempt/before.serial" | "$B" tr -d '\r')" != "$p0_prompt" ]; then
    p0_reason=observed_prompt_mismatch; p0_receipt; exit 3
fi
p0_before_sha=$("$B" sha256sum "$p0_attempt/before.serial" | "$B" awk '{print $1}')
if "$B" grep -Fq "$p0_nonce" "$p0_attempt/before.serial"; then
    p0_reason=nonce_not_fresh; p0_receipt; exit 3
fi
# Formatting keeps complete response markers out of the echoed input line.
{
    printf '%s' "printf '\nP1-BEGIN:%s\n' '"; printf '%s' "$p0_nonce"
    printf '%s' "'; uname -m; uname -r; printf 'P1-ARITH:%s\n' "
    printf '%s' '"$((17 * 19 + 23))"'
    printf '%s' "; printf 'P1-END:%s\n' '"; printf '%s' "$p0_nonce"; printf '%s\n' "'"
} > "$p0_attempt/command.txt"
[ "$("$B" stat -c '%s' "$p0_attempt/command.txt")" -lt 512 ] || { p0_reason=payload_too_large; p0_receipt; exit 3; }
p0_command_sha=$("$B" sha256sum "$p0_attempt/command.txt" | "$B" awk '{print $1}')
if ! p0_identity || ! p0_serial_size_valid ||
   [ "$("$B" head -c "$p0_seen" "$p0_sample/serial.log" | "$B" sha256sum | "$B" awk '{print $1}')" != "$p0_before_sha" ]; then
    p0_reason=identity_or_observed_prefix_changed; p0_receipt; exit 3
fi
p0_attempted=true
# Crucially, FIFO redirection is INSIDE the timed child, not on timeout itself.
"$B" timeout -s TERM -k 1 3 "$B" sh -c '
    p0_child_fifo=$1 p0_child_command=$2 p0_child_pid=$3 p0_child_exe=$4 p0_child_inode=$5 p0_child_status=$6 p0_child_B=$7 p0_child_start=$8
    shift 8
    p0_child_serial=$1 p0_child_serial_inode=$2 p0_child_seen=$3 p0_child_before_sha=$4 p0_child_nonce=$5 p0_child_attempt=$6
    [ ! -e "$p0_child_status" ] && [ ! -L "$p0_child_status" ] || exit 70
    kill -0 "$p0_child_pid" 2>/dev/null || exit 71
    [ "$("$p0_child_B" readlink "/proc/$p0_child_pid/exe")" = "$p0_child_exe" ] || exit 72
    exec 3>"$p0_child_fifo" || exit 73
    [ "$("$p0_child_B" stat -Lc "%d:%i" "/proc/$$/fd/3")" = "$p0_child_inode" ] || exit 74
    [ ! -e "$p0_child_status" ] && [ ! -L "$p0_child_status" ] || exit 75
    [ "$("$p0_child_B" readlink "/proc/$p0_child_pid/exe")" = "$p0_child_exe" ] || exit 76
    [ "$("$p0_child_B" sed "s/.*) //" "/proc/$p0_child_pid/stat" | "$p0_child_B" cut -d " " -f 20)" = "$p0_child_start" ] || exit 77
    [ "$("$p0_child_B" stat -Lc "%d:%i" "/proc/$p0_child_pid/fd/0")" = "$p0_child_inode" ] || exit 78
    [ "$("$p0_child_B" stat -c "%d:%i" "$p0_child_serial")" = "$p0_child_serial_inode" ] || exit 79
    [ "$("$p0_child_B" stat -Lc "%d:%i" "/proc/$p0_child_pid/fd/1")" = "$p0_child_serial_inode" ] || exit 80
    p0_child_size=$("$p0_child_B" stat -c "%s" "$p0_child_serial") || exit 81
    case "$p0_child_size" in *[!0-9]*|"") exit 81;; esac
    [ "$p0_child_size" -ge "$p0_child_seen" ] && [ "$p0_child_size" -le 16777216 ] || exit 81
    "$p0_child_B" head -c "$p0_child_size" "$p0_child_serial" > "$p0_child_attempt/prewrite.serial" || exit 82
    [ "$("$p0_child_B" stat -c "%s" "$p0_child_attempt/prewrite.serial")" = "$p0_child_size" ] || exit 82
    [ "$("$p0_child_B" head -c "$p0_child_seen" "$p0_child_attempt/prewrite.serial" | "$p0_child_B" sha256sum | "$p0_child_B" cut -d " " -f 1)" = "$p0_child_before_sha" ] || exit 83
    p0_child_prewrite_sha=$("$p0_child_B" sha256sum "$p0_child_attempt/prewrite.serial" | "$p0_child_B" cut -d " " -f 1)
    [ "$("$p0_child_B" head -c "$p0_child_size" "$p0_child_serial" | "$p0_child_B" sha256sum | "$p0_child_B" cut -d " " -f 1)" = "$p0_child_prewrite_sha" ] || exit 84
    p0_child_now=$("$p0_child_B" stat -c "%s" "$p0_child_serial") || exit 84
    [ "$p0_child_now" -ge "$p0_child_size" ] && [ "$p0_child_now" -le 16777216 ] || exit 84
    if "$p0_child_B" grep -Fq "$p0_child_nonce" "$p0_child_attempt/prewrite.serial"; then exit 85; fi
    [ ! -e "$p0_child_status" ] && [ ! -L "$p0_child_status" ] || exit 86
    printf "%s %s\n" "$p0_child_size" "$p0_child_prewrite_sha" > "$p0_child_attempt/prewrite.validated"
    "$p0_child_B" cat "$p0_child_command" >&3
' p0-one "$p0_sample/input" "$p0_attempt/command.txt" "$p0_pid" "$p0_runtime" "$p0_inode" "$p0_sample/raw-status" "$B" "$p0_start" \
    "$p0_sample/serial.log" "$p0_serial_inode" "$p0_seen" "$p0_before_sha" "$p0_nonce" "$p0_attempt" \
    > "$p0_attempt/writer.stdout" 2> "$p0_attempt/writer.stderr"
p0_writer_status=$?
if [ -f "$p0_attempt/prewrite.serial" ]; then
    p0_prewrite_bytes=$("$B" stat -c '%s' "$p0_attempt/prewrite.serial")
    p0_prewrite_sha=$("$B" sha256sum "$p0_attempt/prewrite.serial" | "$B" awk '{print $1}')
    if [ -f "$p0_attempt/prewrite.validated" ] &&
       [ "$("$B" cat "$p0_attempt/prewrite.validated")" = "$p0_prewrite_bytes $p0_prewrite_sha" ]; then
        p0_prewrite_validated=true
    fi
fi
if p0_identity; then p0_identity_after=true; fi
if [ "$p0_writer_status" -eq 0 ] && [ "$p0_identity_after" = true ] && [ "$p0_prewrite_validated" = true ]; then
    p0_reason=writer_completed_identity_stable
else
    p0_reason=delivery_uncertain_do_not_retry
fi
p0_after_bytes=$("$B" stat -c '%s' "$p0_sample/serial.log")
case "$p0_after_bytes" in *[!0-9]*|'') p0_after_bytes=0; p0_reason=delivery_uncertain_do_not_retry;; esac
if [ "$p0_after_bytes" -le 16777216 ]; then
    "$B" head -c "$p0_after_bytes" "$p0_sample/serial.log" > "$p0_attempt/after.serial"
    p0_after_sha=$("$B" sha256sum "$p0_attempt/after.serial" | "$B" awk '{print $1}')
fi
if [ -f "$p0_sample/raw-status" ]; then "$B" cat "$p0_sample/raw-status" > "$p0_attempt/raw-status.after"; fi
p0_receipt
[ "$p0_reason" = writer_completed_identity_stable ]
