#!/p0/busybox sh
# Dedicated root-owned plan/run only. Never source this file into another shell.
# CPU_BYTES/CPU_SHA identify the fresh native06 five-flag PF gate artifact.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-native06-cpu-control-01
S33=/run/p0/p1-stock-amd64v1-s33-01/sample-33
S33_BINARY=/run/p0/p1-stock-amd64v1-s33-01/runtime/bin/linux_direct16
S33_SHA=81d08ef45a43aba9d2c20e71626cb4060091c4a6a5186d9759ac7615e1a3a25d
PID=20200
START=8209942
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
S33_RAW=3
S33_END=2026-12-18T22:41:42Z
CPU=$D/x64-pf-continuation
CPU_BYTES=992336
CPU_SHA=18fa595cb78b014183ad7f7c635a12f7f2ef60bd5a9b541a9aa8172b65ce0a35
SOURCE=7ab2dba946c5c89ef3e161faefe6e0fb8d29e134
SOURCE_TREE=e1fb77286f669dc231e791ead0aaff059b0da1b8
BUILDER_COMMIT=668d9dead2fadbdea3a206fd9b15a5b18c15f70d
BUILDER_SHA=6ae5f2ff0acf353bd5a5b9d9f2d447c9776997d0fae802a125645e83821077be
CPU_FLAGS='-DSKR_DIAGNOSTIC_TRACK_OS_XMM -DSKR_DIAGNOSTIC_X87_SOFTFLOAT -DSKR_DIAGNOSTIC_SSE_SOFTFLOAT -DSKR_DIAGNOSTIC_SSE_UNMASKED -DSKR_DIAGNOSTIC_PROBE_AMD64_V1'
REFERENCE_MARKER='Page-fault continuation reference: recovery and precise retry guards PASS'
NATIVE_MARKER='Page-fault continuation native: recovery and precise retry guards PASS'

die() { printf 'NATIVE06_CONTROL_REFUSED %s\n' "$1" >&2; exit "${2:-2}"; }
decimal() { case "$1" in ''|*[!0-9]*) return 1;; esac; }
value() { [ -f "$1" ] && [ ! -L "$1" ] && "$B" cat "$1"; }
canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }
owned() { owned_mode=$("$B" stat -c %a "$1") && [ "$("$B" stat -c %u "$1")" = 0 ] && [ "$((0$owned_mode & 0022))" -eq 0 ]; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {print $1; n++} END {exit(n!=1)}'; }
private_dir() { [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
regular() { [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" && owned "$1" && [ "$("$B" stat -c %h "$1")" = 1 ]; }
seal() { regular "$1" && [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]; }
starttime() { "$B" sed 's/.*) //' "$1" | "$B" awk 'NF>=20 {print $20; n++} END {exit(n!=1)}'; }

hex64() { [ "${#1}" -eq 64 ] && case "$1" in *[!0-9a-f]*) return 1;; esac; }
validate_cpu_pins() {
    decimal "$CPU_BYTES" && [ "${#CPU_BYTES}" -le 7 ] &&
        [ "$CPU_BYTES" -gt 0 ] && [ "$CPU_BYTES" -le 4194304 ] && hex64 "$CPU_SHA"
}
closed_s33() {
    private_dir "$S33" && [ "$(value "$S33/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S33/runner-pid")" = "$PID" ] && regular "$S33/runner-start.stat" &&
        [ "$(starttime "$S33/runner-start.stat")" = "$START" ] &&
        [ "$("$B" awk '{print $1}' "$S33/runner-start.stat")" = "$PID" ] &&
        regular "$S33_BINARY" && [ "$(sha "$S33_BINARY")" = "$S33_SHA" ] &&
        [ ! -e "/proc/$PID" ] &&
        [ "$(value "$S33/raw-status")" = "$S33_RAW" ] &&
        [ "$(value "$S33/end.utc")" = "$S33_END" ] || return 1
    printf 'closed status=%s end=%s\n' "$S33_RAW" "$S33_END"
}
control_success() {
    [ "$status" -eq 0 ] && [ ! -s "$record/stderr" ] &&
        [ "$("$B" grep -Fxc "$REFERENCE_MARKER" "$record/stdout")" = 1 ] &&
        [ "$("$B" grep -Fxc "$NATIVE_MARKER" "$record/stdout")" = 1 ]
}
host_identity() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
        [ "$(value /proc/sys/kernel/random/boot_id)" = "$BOOT" ] && private_dir "$D" || return 1
    case "$("$B" stat -f -c %t "$D")" in 858458f6|1021994) ;; *) return 1;; esac
    "$B" od -An -w16 -tu8 /proc/self/auxv | "$B" awk '$1==6 {if($2==4096) good++; else bad=1} END {exit(good!=1 || bad)}'
}
no_guest_process() {
    for command in /proc/[0-9]*/cmdline; do
        process=${command%/cmdline}
        [ -d "$process" ] || continue
        argv=$("$B" tr '\000' '\n' < "$command" 2>/dev/null) || { [ ! -d "$process" ] && continue; return 1; }
        printf '%s\n' "$argv" | "$B" grep -Eq '(^|/)(linux_direct16|ld16-fixed-replay[^/]*|ld16-reference[^/]*|linux-replay)$'
        found=$?
        [ "$found" -eq 1 ] || return 1
    done
}
control_capacity() {
    # Closed-S33 only. No RssAnon, file, shared, COW or cached-memory credit.
    "$B" awk '
        $1=="MemFree:" || $1=="CmaFree:" || $1=="SwapTotal:" {
            if(NF!=3 || $2!~/^[0-9]+$/ || length($2)>10 || $3!="kB" || seen[$1]++) bad=1
            value[$1]=$2
        }
        END {
            if(bad || seen["MemFree:"]!=1 || seen["CmaFree:"]!=1 || seen["SwapTotal:"]!=1 ||
               value["SwapTotal:"]!=0 || value["CmaFree:"]>value["MemFree:"]) {print "invalid memory snapshot";exit 2}
            remaining=(value["MemFree:"]-value["CmaFree:"])*1024-(128+40)*1048576
            printf "{\"host_reserve_bytes\":134217728,\"control_envelope_bytes\":41943040,\"remaining_bytes\":%.0f,\"active_guest_credit_bytes\":0}\n",remaining
            exit(remaining<0?3:0)
        }' "$1"
}
snapshot() {
    "$B" cat /proc/meminfo > "$record/$1.meminfo" &&
        "$B" cat /proc/mounts > "$record/$1.mounts" &&
        "$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$record/$1.utc"
}
prepare_priority() {
    # This file is invoked as a dedicated sh process, never sourced. Renice
    # this still-running owner before fork; the child then inherits nice 19.
    "$B" cat "/proc/$$/stat" > "$record/priority-owner.before.stat" || return 1
    owner_start=$(starttime "$record/priority-owner.before.stat") || return 1
    printf '%s %s\n' "$$" "$owner_start" > "$record/priority-owner"
    "$B" renice 19 -p "$$" > "$record/priority.stdout" 2> "$record/priority.stderr" || return 1
    "$B" cat "/proc/$$/stat" > "$record/priority-owner.after.stat" || return 1
    [ "$(starttime "$record/priority-owner.after.stat")" = "$owner_start" ] || return 1
    "$B" sed 's/.*) //' "$record/priority-owner.after.stat" |
        "$B" awk 'NF>=17 {if($17==19) good++; else bad=1} END {exit(good!=1 || bad)}' || return 1
    printf 'requested_nice=19 verified_owner_nice=19 method=self-renice-before-fork\n' > "$record/priority-policy"
}

[ "$#" -eq 1 ] || die arguments
case "$1" in
plan)
    printf 'native06 PF control plan: CPU=%s bytes=%s sha256=%s\n' "$CPU" "$CPU_BYTES" "$CPU_SHA"
    printf 'run requires exact closed S33, no guest process, host128MiB + control40MiB above CMA; no active/RSS credit\n'
    printf 'AS=32MiB stack=1MiB cpu=30s wall=60s grace=2s nice=19 method=verified-self-renice\n'
    printf 'source=%s tree=%s builder=%s builder_sha256=%s\n' "$SOURCE" "$SOURCE_TREE" "$BUILDER_COMMIT" "$BUILDER_SHA"
    printf 'required_profile=experimental-amd64-v1 flags=%s libraries=x87-softfloat,softfloat\n' "$CPU_FLAGS"
    exit 0;;
run) ;; *) die mode;;
esac
# The 40 MiB envelope covers AS32 MiB, at most 4 MiB of staged CPU file,
# and 4 MiB for this small supervisor, records and control overhead.
validate_cpu_pins || die unresolved_or_invalid_cpu_pins
host_identity || die host_identity
state_before=$(closed_s33) || die s33_not_exactly_closed
no_guest_process || die guest_not_quiescent
seal "$CPU" "$CPU_BYTES" "$CPU_SHA" && [ -x "$CPU" ] || die cpu_seal
record=$D/run-attempt-$$
"$B" mkdir "$record" || die record_reuse
printf '%s\n' "$state_before" > "$record/s33.before"
printf 'source=%s\ntree=%s\nbuilder=%s\nbuilder_sha256=%s\nCPU_BYTES=%s\nCPU_SHA=%s\nCPPFLAGS=-Iinclude -UNDEBUG %s\nLIBRARIES=x87-softfloat,softfloat\n' \
    "$SOURCE" "$SOURCE_TREE" "$BUILDER_COMMIT" "$BUILDER_SHA" "$CPU_BYTES" "$CPU_SHA" "$CPU_FLAGS" > "$record/build-contract"
snapshot before || die snapshot
control_capacity "$record/before.meminfo" > "$record/admission.json" || die memory_admission 3
[ "$(closed_s33)" = "$state_before" ] && no_guest_process && host_identity || die changed_host
prepare_priority || die priority_setup
"$B" mkdir "$D/run-once" || die run_reuse
(
    unset EXO_NATIVE_CAPTURE_DIR LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH QEMU_LOG QEMU_STRACE
    ulimit -c 0 && ulimit -s 1024 && ulimit -v 32768 && ulimit -t 30 || exit 2
    # Inherit the verified owner's nice 19; target has no nice applet.
    exec "$B" timeout -s TERM -k 2 60 "$CPU"
) < /dev/null > "$record/stdout" 2> "$record/stderr" &
control_pid=$!
printf '%s\n' "$control_pid" > "$record/control-pid"
[ ! -r "/proc/$control_pid/stat" ] || "$B" cat "/proc/$control_pid/stat" > "$record/control-start.stat"
wait "$control_pid"; status=$?
printf '%s\n' "$status" > "$record/raw-status"
snapshot after || die snapshot
state_after=$(closed_s33) || die s33_identity_after
printf '%s\n' "$state_after" > "$record/s33.after"
[ "$state_after" = "$state_before" ] && no_guest_process && host_identity || die changed_host_after
seal "$CPU" "$CPU_BYTES" "$CPU_SHA" || die cpu_changed_after
control_success || die cpu_control_failed 3
printf 'NATIVE06_PF_CONTROL_PASS record=%s kde_claimed=false\n' "$record"
