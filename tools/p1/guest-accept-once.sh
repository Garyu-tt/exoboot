#!/p0/busybox sh
# One RAM-host delivery attempt. Never run before the operator sees the guest prompt.
# v2 preserves that exact observed prefix while allowing later append-only UART text.
# The shared acceptance-once directory prevents retries through either helper version.
# Usage: sh guest-accept-once.sh SAMPLE_DIR RUNTIME EXPECTED_SHA256 NONCE_HEX32 OBSERVED_BYTES
#        [--private-loader LOADER EXPECTED_LOADER_SHA256]
# P0_ACCEPT_BUSYBOX may name a local BusyBox for synthetic transport tests.
# P0_ACCEPT_PROMPT selects the observed diagnostic, Alpine or stock GPU shell prompt.
set -fu
umask 077
B=${P0_ACCEPT_BUSYBOX:-/p0/busybox}
p0_prompt=${P0_ACCEPT_PROMPT:-'skrillex-p1# '}
case "$p0_prompt" in 'skrillex-p1# '|'skrillex-alpine# '|'skrillex-stock-gpu# ') ;; *) exit 2;; esac
[ "$#" -eq 5 ] || [ "$#" -eq 8 ] || { printf '%s\n' 'usage: SAMPLE_DIR RUNTIME EXPECTED_SHA256 NONCE_HEX32 OBSERVED_BYTES [--private-loader LOADER EXPECTED_LOADER_SHA256]' >&2; exit 2; }
p0_sample=$1 p0_runtime=$2 p0_sha=$3 p0_nonce=$4 p0_seen=$5
p0_mode=direct p0_loader='' p0_loader_sha=''
if [ "$#" -eq 8 ]; then
    [ "$6" = --private-loader ] || exit 2
    p0_mode=private-loader p0_loader=$7 p0_loader_sha=$8
    case "$p0_loader" in /*) ;; *) exit 2;; esac
    case "$p0_loader:$p0_loader_sha" in *[!A-Za-z0-9_./:-]*) exit 2;; esac
    case "$p0_loader_sha" in *[!0-9a-f]*|'') exit 2;; esac
    [ "${#p0_loader_sha}" -eq 64 ] || exit 2
    [ "$p0_loader" = "$("$B" readlink -f "$p0_loader")" ] || exit 2
    [ -f "$p0_loader" ] && [ ! -L "$p0_loader" ] || exit 2
fi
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
[ -f "$p0_runtime" ] && [ ! -L "$p0_runtime" ] || exit 2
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
p0_exe=$p0_runtime p0_exe_sha=$p0_sha
if [ "$p0_mode" = private-loader ]; then p0_exe=$p0_loader p0_exe_sha=$p0_loader_sha; fi
p0_runtime_inode=$("$B" stat -c '%d:%i' "$p0_runtime")
p0_exe_inode=$("$B" stat -c '%d:%i' "$p0_exe")
p0_runtime_dev=${p0_runtime_inode%:*}
p0_runtime_ino=${p0_runtime_inode#*:}
# Linux dev_t encoding, converted to the hexadecimal major:minor in /proc/maps.
p0_map_dev=$(printf '%02x:%02x' "$(( ((p0_runtime_dev >> 8) & 4095) | ((p0_runtime_dev >> 32) & 4294963200) ))" "$(( (p0_runtime_dev & 255) | ((p0_runtime_dev >> 12) & 4294967040) ))")
p0_cmdline_sha='' p0_maps_sha=''
p0_writer_status=null p0_before_sha='' p0_after_bytes=0 p0_after_sha='' p0_command_sha=''
p0_identity_after=false p0_attempted=false p0_reason=preflight_refused
p0_prewrite_bytes=0 p0_prewrite_sha='' p0_prewrite_validated=false
p0_receipt() {
    printf '{\n  "schema":"p0-guest-input-delivery-v2",\n  "sample_dir":"%s",\n  "runtime":"%s",\n  "runtime_sha256":"%s",\n  "runner_pid":%s,\n  "runner_starttime":"%s",\n  "host_boot_id":"%s",\n  "fifo_device_inode":"%s",\n  "serial_device_inode":"%s",\n  "nonce":"%s",\n  "observed_prompt_bytes":%s,\n  "serial_before_sha256":"%s",\n  "serial_prewrite_bytes":%s,\n  "serial_prewrite_sha256":"%s",\n  "serial_prewrite_validated":%s,\n  "command_sha256":"%s",\n  "write_attempted":%s,\n  "writer_status":%s,\n  "writer_timeout_seconds":3,\n  "identity_after_valid":%s,\n  "serial_after_bytes":%s,\n  "serial_after_sha256":"%s",\n  "result":"%s",\n  "guest_acknowledgement_claimed":false,\n  "qualification":"FIFO writer success is delivery evidence only. before.serial pins the operator-observed prompt prefix; prewrite.serial pins the full bounded UART prefix captured inside the timed child before writing. Later UART append is permitted. A complete later nonce/architecture/kernel/arithmetic/prompt response must be assessed separately; never retry this sample after an uncertain attempt."\n}\n' \
      "$p0_sample" "$p0_runtime" "$p0_sha" "$p0_pid" "$p0_start" "$p0_boot" "$p0_inode" "$p0_serial_inode" "$p0_nonce" "$p0_seen" "$p0_before_sha" "$p0_prewrite_bytes" "$p0_prewrite_sha" "$p0_prewrite_validated" "$p0_command_sha" "$p0_attempted" "$p0_writer_status" "$p0_identity_after" "$p0_after_bytes" "$p0_after_sha" "$p0_reason" > "$p0_attempt/delivery.json"
    # Kept separate so existing v2 delivery-receipt consumers remain compatible.
    printf '{\n  "schema":"p1-guest-input-process-identity-v1",\n  "mode":"%s",\n  "loader":"%s",\n  "loader_sha256":"%s",\n  "runtime":"%s",\n  "runtime_sha256":"%s",\n  "runtime_device_inode":"%s",\n  "process_executable":"%s",\n  "process_executable_device_inode":"%s",\n  "cmdline_sha256":"%s",\n  "runtime_mappings_sha256":"%s",\n  "identity_helper_sha256":"%s",\n  "observed_prompt":"%s",\n  "qualification":"Raw cmdline and bounded maps snapshots accompany the receipt. Private-loader mode requires the exact pinned loader, runtime pathname/device/inode/executable mapping and accepted loader argv prefix. The exact raw argv and runtime mappings are revalidated inside the timed child after opening FIFO and immediately before the single write. This is process/delivery evidence, not guest acknowledgement."\n}\n' \
      "$p0_mode" "$p0_loader" "$p0_loader_sha" "$p0_runtime" "$p0_sha" "$p0_runtime_inode" "$p0_exe" "$p0_exe_inode" "$p0_cmdline_sha" "$p0_maps_sha" "$p0_identity_helper_sha" "$p0_prompt" > "$p0_attempt/process-identity.json"
    printf '%s\n' "$p0_started" > "$p0_attempt/start.uptime"
    "$B" cat /proc/uptime > "$p0_attempt/end.uptime"
}
# Store the same fixed check implementation for the parent and timed child.
# It is generated under the already-reserved, private, never-reused attempt dir.
"$B" cat > "$p0_attempt/identity.sh" <<'P0_IDENTITY'
p0_identity() {
    p0_capture=$p0_attempt/$1
    [ ! -e "$p0_sample/raw-status" ] && [ ! -L "$p0_sample/raw-status" ] || return 1
    [ -p "$p0_sample/input" ] && [ ! -L "$p0_sample/input" ] || return 1
    [ -f "$p0_sample/runner-pid" ] && [ ! -L "$p0_sample/runner-pid" ] || return 1
    [ -f "$p0_sample/serial.log" ] && [ ! -L "$p0_sample/serial.log" ] || return 1
    [ "$("$B" cat "$p0_sample/runner-pid")" = "$p0_pid" ] || return 1
    kill -0 "$p0_pid" 2>/dev/null || return 1
    [ "$("$B" readlink "/proc/$p0_pid/exe")" = "$p0_exe" ] || return 1
    [ "$("$B" sed 's/.*) //' "/proc/$p0_pid/stat" | "$B" awk '{print $20}')" = "$p0_start" ] || return 1
    [ "$("$B" stat -c '%d:%i' "$p0_sample/input")" = "$p0_inode" ] || return 1
    [ "$("$B" stat -Lc '%d:%i' "/proc/$p0_pid/fd/0")" = "$p0_inode" ] || return 1
    [ "$("$B" stat -c '%d:%i' "$p0_sample/serial.log")" = "$p0_serial_inode" ] || return 1
    [ "$("$B" stat -Lc '%d:%i' "/proc/$p0_pid/fd/1")" = "$p0_serial_inode" ] || return 1
    [ -f "$p0_runtime" ] && [ ! -L "$p0_runtime" ] || return 1
    [ "$("$B" stat -c '%d:%i' "$p0_runtime")" = "$p0_runtime_inode" ] || return 1
    [ "$("$B" sha256sum "$p0_runtime" | "$B" awk '{print $1}')" = "$p0_sha" ] || return 1
    [ -f "$p0_exe" ] && [ ! -L "$p0_exe" ] || return 1
    [ "$("$B" stat -c '%d:%i' "$p0_exe")" = "$p0_exe_inode" ] || return 1
    [ "$("$B" stat -Lc '%d:%i' "/proc/$p0_pid/exe")" = "$p0_exe_inode" ] || return 1
    [ "$("$B" sha256sum "$p0_exe" | "$B" awk '{print $1}')" = "$p0_exe_sha" ] || return 1
    [ "$("$B" sha256sum "/proc/$p0_pid/exe" | "$B" awk '{print $1}')" = "$p0_exe_sha" ] || return 1
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$p0_boot" ] || return 1
    "$B" head -c 65537 "/proc/$p0_pid/cmdline" > "$p0_capture.cmdline" || return 1
    p0_capture_bytes=$("$B" stat -c '%s' "$p0_capture.cmdline") || return 1
    [ "$p0_capture_bytes" -gt 0 ] && [ "$p0_capture_bytes" -le 65536 ] || return 1
    # NUL-delimited raw evidence is authoritative; newline-bearing argv is refused.
    [ "$("$B" tr -d '\000' < "$p0_capture.cmdline" | "$B" wc -l)" -eq 0 ] || return 1
    [ "$("$B" tail -c 1 "$p0_capture.cmdline" | "$B" od -An -tx1 | "$B" tr -d ' \n')" = 00 ] || return 1
    "$B" tr '\000' '\n' < "$p0_capture.cmdline" > "$p0_capture.argv" || return 1
    if [ "$p0_mode" = private-loader ]; then
        # Permit the existing private-library launcher, with either option order.
        # Neither arbitrary loader options nor a runtime name merely in guest args
        # can masquerade as the actual executable selected by ld-linux.
        "$B" awk -v loader="$p0_loader" -v runtime="$p0_runtime" '
            NR == 1 {if ($0 != loader) bad=1; next}
            !found {
                if (want) {if ($0 == "") bad=1; want=0; next}
                if ($0 == "--inhibit-cache" && !cache++) next
                if ($0 == "--library-path" && !library++) {want=1; next}
                if ($0 == runtime) {found=1; next}
                bad=1; next
            }
            $0 == "--serial-stdin" {serial++}
            END {exit (bad || want || !found || serial != 1)}
        ' "$p0_capture.argv" || return 1
        "$B" head -c 1048577 "/proc/$p0_pid/maps" > "$p0_capture.maps" || return 1
        p0_capture_bytes=$("$B" stat -c '%s' "$p0_capture.maps") || return 1
        [ "$p0_capture_bytes" -gt 0 ] && [ "$p0_capture_bytes" -le 1048576 ] || return 1
        "$B" awk -v runtime="$p0_runtime" -v dev="$p0_map_dev" -v ino="$p0_runtime_ino" '
            $6 == runtime {
                if (NF != 6 || $4 != dev || ("i:" $5) != ("i:" ino)) bad=1
                if (index($2,"x")) executable=1
                print
            }
            END {exit (bad || !executable)}
        ' "$p0_capture.maps" > "$p0_capture.runtime-maps" || return 1
        p0_current_maps=$("$B" sha256sum "$p0_capture.runtime-maps" | "$B" awk '{print $1}')
        [ -z "$p0_maps_sha" ] || [ "$p0_current_maps" = "$p0_maps_sha" ] || return 1
        p0_maps_sha=$p0_current_maps
    else
        "$B" grep -qx -- '--serial-stdin' "$p0_capture.argv" || return 1
    fi
    p0_current_cmdline=$("$B" sha256sum "$p0_capture.cmdline" | "$B" awk '{print $1}')
    [ -z "$p0_cmdline_sha" ] || [ "$p0_current_cmdline" = "$p0_cmdline_sha" ] || return 1
    p0_cmdline_sha=$p0_current_cmdline
    [ "$("$B" readlink "/proc/$p0_pid/exe")" = "$p0_exe" ] &&
    [ "$("$B" sed 's/.*) //' "/proc/$p0_pid/stat" | "$B" awk '{print $20}')" = "$p0_start" ]
}
P0_IDENTITY
p0_identity_helper_sha=$("$B" sha256sum "$p0_attempt/identity.sh" | "$B" awk '{print $1}')
. "$p0_attempt/identity.sh"
p0_serial_size_valid() {
    p0_size=$("$B" stat -c '%s' "$p0_sample/serial.log") || return 1
    case "$p0_size" in *[!0-9]*|'') return 1;; esac
    [ "$p0_size" -ge "$p0_seen" ] && [ "$p0_size" -le 16777216 ]
}
if ! p0_identity identity.initial || [ -z "$p0_start" ] || [ -z "$p0_inode" ] || [ -z "$p0_serial_inode" ] ||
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
if ! p0_identity identity.before-child || ! p0_serial_size_valid ||
   [ "$("$B" head -c "$p0_seen" "$p0_sample/serial.log" | "$B" sha256sum | "$B" awk '{print $1}')" != "$p0_before_sha" ]; then
    p0_reason=identity_or_observed_prefix_changed; p0_receipt; exit 3
fi
p0_attempted=true
export B p0_attempt p0_sample p0_runtime p0_sha p0_mode p0_loader p0_loader_sha
export p0_pid p0_exe p0_exe_sha p0_start p0_inode p0_serial_inode p0_boot
export p0_runtime_inode p0_runtime_ino p0_exe_inode p0_map_dev p0_cmdline_sha p0_maps_sha
export p0_seen p0_before_sha p0_nonce p0_command_sha p0_identity_helper_sha
# Crucially, FIFO redirection is INSIDE the timed child, not on timeout itself.
"$B" timeout -s TERM -k 1 3 "$B" sh -c '
    set -fu
    [ "$("$B" sha256sum "$p0_attempt/identity.sh" | "$B" cut -d " " -f 1)" = "$p0_identity_helper_sha" ] || exit 70
    . "$p0_attempt/identity.sh"
    p0_identity identity.child-before-open || exit 71
    exec 3>"$p0_sample/input" || exit 73
    [ "$("$B" stat -Lc "%d:%i" "/proc/$$/fd/3")" = "$p0_inode" ] || exit 74
    p0_identity identity.child-after-open || exit 76
    p0_child_size=$("$B" stat -c "%s" "$p0_sample/serial.log") || exit 81
    case "$p0_child_size" in *[!0-9]*|"") exit 81;; esac
    [ "$p0_child_size" -ge "$p0_seen" ] && [ "$p0_child_size" -le 16777216 ] || exit 81
    "$B" head -c "$p0_child_size" "$p0_sample/serial.log" > "$p0_attempt/prewrite.serial" || exit 82
    [ "$("$B" stat -c "%s" "$p0_attempt/prewrite.serial")" = "$p0_child_size" ] || exit 82
    [ "$("$B" head -c "$p0_seen" "$p0_attempt/prewrite.serial" | "$B" sha256sum | "$B" cut -d " " -f 1)" = "$p0_before_sha" ] || exit 83
    p0_child_prewrite_sha=$("$B" sha256sum "$p0_attempt/prewrite.serial" | "$B" cut -d " " -f 1)
    [ "$("$B" head -c "$p0_child_size" "$p0_sample/serial.log" | "$B" sha256sum | "$B" cut -d " " -f 1)" = "$p0_child_prewrite_sha" ] || exit 84
    p0_child_now=$("$B" stat -c "%s" "$p0_sample/serial.log") || exit 84
    [ "$p0_child_now" -ge "$p0_child_size" ] && [ "$p0_child_now" -le 16777216 ] || exit 84
    if "$B" grep -Fq "$p0_nonce" "$p0_attempt/prewrite.serial"; then exit 85; fi
    p0_identity identity.prewrite || exit 86
    [ "$("$B" sha256sum "$p0_attempt/command.txt" | "$B" cut -d " " -f 1)" = "$p0_command_sha" ] || exit 87
    printf "%s %s\n" "$p0_child_size" "$p0_child_prewrite_sha" > "$p0_attempt/prewrite.validated"
    "$B" cat "$p0_attempt/command.txt" >&3
' p0-one \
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
if p0_identity identity.after; then p0_identity_after=true; fi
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
