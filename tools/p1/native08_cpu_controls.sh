#!/p0/busybox sh
# Dedicated root invocation; seven bounded, sequential CPU controls only.
# No guest launch, transfer, capture, USB, package install or deletion.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-native08-cpu-control-01
S34=/run/p0/p1-stock-amd64v1-s34-01/sample-34
S34_BINARY=/run/p0/p1-stock-amd64v1-s34-01/runtime/bin/linux_direct16
S34_SHA=4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d
PID=31202
START=8978916
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
SOURCE=64c5419c45cda6601aad7460e52143e2310769e9
SOURCE_TREE=169831b05a446f8bc4dcda310fd5ccf5e60d9c95
BUILDER_COMMIT=4ba150e7b3da98887d35a48ec4001db51fb67ab7
BUILDER_SHA=64b8876d84d3ab8ef5d1874b968d668c019ac9c36a85d25511fdc3b2d4f55058
CPU_FLAGS='-DSKR_DIAGNOSTIC_TRACK_OS_XMM -DSKR_DIAGNOSTIC_X87_SOFTFLOAT -DSKR_DIAGNOSTIC_SSE_SOFTFLOAT -DSKR_DIAGNOSTIC_SSE_UNMASKED -DSKR_DIAGNOSTIC_PROBE_AMD64_V1'
PF_BYTES=992376
PF_SHA=9628fa0b1e164387c7464ab43e25a31f8e623c3481e9cc51b21f2a131cfa6a9a
GP_BYTES=992648
GP_SHA=4e7070cafa151e2e8fb5be40dbac6efb2df5a0a5c8845d1d66bd117d4d43d869
MOVS_BYTES=1129552
MOVS_SHA=65c50f43f3f7ab239ba82a6f328d18b0eacf05f9ae93634c332facd678e1d2b1
DENSE_BYTES=926288
DENSE_SHA=65529293cb445dd23ecf2c7e7feec92405cceca0d1552c4dfc210ea7fa087618

PRIVILEGED_GP_BYTES=992920
PRIVILEGED_GP_SHA=81f3eb2d36de29dd48a1756e43d3043156b493540664fc6ad5f48f1a7516970f
DIVIDE_FAULT_BYTES=992912
DIVIDE_FAULT_SHA=c73817fc0adea65f73bd059b6943ffd2294aec1d7aa00b63d199068644d07e26
USER_IO_BYTES=993544
USER_IO_SHA=4e9b26cdaeb4311a6eaffeb9ed9937fbf208be672217ef8f800e0666dbbc307f

select_control() {
    case "$1" in
    pf) CPU=$D/x64-pf-continuation; CPU_BYTES=$PF_BYTES; CPU_SHA=$PF_SHA;;
    gp) CPU=$D/x64-user-gp; CPU_BYTES=$GP_BYTES; CPU_SHA=$GP_SHA;;
    movs) CPU=$D/x64-movs-page; CPU_BYTES=$MOVS_BYTES; CPU_SHA=$MOVS_SHA;;
    dense) CPU=$D/cache-density-dense; CPU_BYTES=$DENSE_BYTES; CPU_SHA=$DENSE_SHA;;
    privileged_gp) CPU=$D/x64-privileged-gp; CPU_BYTES=$PRIVILEGED_GP_BYTES; CPU_SHA=$PRIVILEGED_GP_SHA;;
    divide_fault) CPU=$D/x64-divide-fault; CPU_BYTES=$DIVIDE_FAULT_BYTES; CPU_SHA=$DIVIDE_FAULT_SHA;;
    user_io) CPU=$D/x64-user-io; CPU_BYTES=$USER_IO_BYTES; CPU_SHA=$USER_IO_SHA;;
    *) return 1;;
    esac
}

die() { printf 'NATIVE08_CONTROL_REFUSED %s\n' "$1" >&2; exit "${2:-2}"; }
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
hex40() { [ "${#1}" -eq 40 ] && case "$1" in *[!0-9a-f]*) return 1;; esac; }
validate_build_pins() {
    hex40 "$SOURCE" && hex40 "$SOURCE_TREE" && hex40 "$BUILDER_COMMIT" && hex64 "$BUILDER_SHA"
}
validate_cpu_pins() {
    decimal "$CPU_BYTES" && [ "${#CPU_BYTES}" -le 7 ] &&
        [ "$CPU_BYTES" -gt 0 ] && [ "$CPU_BYTES" -le 4194304 ] && hex64 "$CPU_SHA"
}
closed_s34() {
    private_dir "$S34" && [ "$(value "$S34/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S34/start.utc")" = 2026-12-18T23:36:13Z ] &&
        [ "$(value "$S34/runner-pid")" = "$PID" ] && regular "$S34/runner-start.stat" &&
        [ "$(starttime "$S34/runner-start.stat")" = "$START" ] &&
        [ "$("$B" awk '{print $1}' "$S34/runner-start.stat")" = "$PID" ] &&
        regular "$S34_BINARY" && [ "$(sha "$S34_BINARY")" = "$S34_SHA" ] &&
        [ "$(value "$S34/raw-status")" = "$S34_RAW" ] &&
        [ "$(value "$S34/end.utc")" = "$S34_END" ] &&
        regular "$S34/completion.json" && regular "$S34/supervisor.stdout" &&
        printf '{"schema":"p1-s34-completion-v1","runner_raw_status":%s,"guest_acceptance_claimed":false,"kde_claimed":false,"frame_evidence":"raw native-presenter producer/consumer lines in runner.log"}\n' "$S34_RAW" |
            "$B" cmp -s - "$S34/completion.json" &&
        "$B" grep -Fx "S34_COMPLETE raw_status=$S34_RAW" "$S34/supervisor.stdout" >/dev/null || return 1
    for name in runner-pid supervisor-pid memory-observer.pid launcher-pid; do
        owner=$(value "$S34/$name") || return 1
        decimal "$owner" && [ "${#owner}" -le 10 ] && [ "$owner" -gt 1 ] &&
            [ ! -e "/proc/$owner" ] || return 1
    done
    printf 'closed status=%s end=%s\n' "$S34_RAW" "$S34_END"
}

control_success() {
    [ "$status" -eq 0 ] && [ ! -s "$record/stderr" ] || return 1
    expected=$record/expected.stdout
    case "$control" in
    pf) printf '%s\n' 'Page-fault continuation reference: recovery and precise retry guards PASS' \
        'Page-fault continuation native: recovery and precise retry guards PASS' > "$expected";;
    gp) printf '%s\n' 'CPL3 CLI/STI/HLT reference: precise #GP recovery, atomic refusal, fetch priority PASS' \
        'CPL3 CLI/STI/HLT native: precise #GP recovery, atomic refusal, fetch priority PASS' > "$expected";;
    movs) printf '%s\n' 'MOVS page semantics: mode=0 checkpoints=1082 native=0 digest=ab80888ce08fb07c PASS' \
        'MOVS page semantics: mode=1 checkpoints=1082 native=0 digest=ab80888ce08fb07c PASS' > "$expected";;
    dense) printf '%s\n' \
        'Fixed cache density session dense: ownership, invalid bases, reset, caller field mutation: PASS' \
        '{"native_all_slots":"dense","slots":1536,"hits":3072,"emitter_calls":1536,"syncs":1536}' \
        '{"case":"384-block-capacity-dense","ways":2,"distinct_pcs":384,"iterations":64,"retired":49153,"native_blocks":24576,"hits":24192,"emissions":384,"sync_calls":384,"sync_bytes":178264,"largest_emission":552,"rax":24512}' \
        '{"native_overflow":"dense","retired":113,"blocks":8,"hits":0,"emitter_calls":16,"syncs":8,"code_bytes":5448}' \
        'Fixed cache density native dense: capacity, overflow, sessions, reference equivalence: PASS' > "$expected";;
    privileged_gp) printf '%s\n' \
        'CPL3 privileged reference: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS' \
        'CPL3 privileged native: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS' > "$expected";;
    divide_fault) printf '%s\n' \
        'DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS' \
        'DIV/IDIV #DE mode=1 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS' > "$expected";;
    user_io) printf '%s\n' \
        'IN/OUT diagnostic absent-map #GP mode=0 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS' \
        'IN/OUT diagnostic absent-map #GP mode=1 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS' > "$expected";;
    *) return 1;;
    esac
    "$B" cmp -s "$expected" "$record/stdout"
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
    # Closed-S34 only. No RssAnon, file, shared, COW or cached-memory credit.
    "$B" awk '
        $1=="MemFree:" || $1=="CmaFree:" || $1=="SwapTotal:" {
            if(NF!=3 || $2!~/^[0-9]+$/ || length($2)>10 || $3!="kB" || seen[$1]++) bad=1
            value[$1]=$2
        }
        END {
            if(bad || seen["MemFree:"]!=1 || seen["CmaFree:"]!=1 || seen["SwapTotal:"]!=1 ||
               value["SwapTotal:"]!=0 || value["CmaFree:"]>value["MemFree:"]) {print "invalid memory snapshot";exit 2}
            remaining=(value["MemFree:"]-value["CmaFree:"])*1024-(128+100)*1048576
            printf "{\"host_reserve_bytes\":134217728,\"control_envelope_bytes\":104857600,\"remaining_bytes\":%.0f,\"active_guest_credit_bytes\":0}\n",remaining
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


[ "$#" -ge 1 ] || die arguments
case "$1" in
plan)
    [ "$#" -eq 1 ] || die arguments
    printf 'native08 controls: PF, user GP, REP MOVS, dense cache, privileged GP, divide fault, user I/O; sequential, static AArch64\n'
    printf 'run RAW END_UTC requires observed closed S34, all owners absent and no guest process\n'
    printf 'host128MiB + control100MiB above CMA; AS64MiB stack2MiB cpu30s wall60s grace2s nice19 per control\n'
    printf 'source=%s tree=%s builder=%s builder_sha256=%s\n' "$SOURCE" "$SOURCE_TREE" "$BUILDER_COMMIT" "$BUILDER_SHA"
    for control in pf gp movs dense privileged_gp divide_fault user_io; do
        select_control "$control" || die selection
        printf '%s bytes=%s sha256=%s\n' "$CPU" "$CPU_BYTES" "$CPU_SHA"
    done
    exit 0;;
run) [ "$#" -eq 3 ] || die arguments;;
*) die mode;;
esac
S34_RAW=$2 S34_END=$3
# Do not access hardware or create records while any artifact remains unsealed.
for control in pf gp movs dense privileged_gp divide_fault user_io; do
    select_control "$control" && validate_cpu_pins || die unresolved_or_invalid_cpu_pins
done
validate_build_pins || die unresolved_or_invalid_build_pins
decimal "$S34_RAW" && [ "${#S34_RAW}" -le 3 ] && [ "$S34_RAW" -le 255 ] || die raw_status
[ "$S34_RAW" = "$(printf '%d' "$S34_RAW")" ] || die raw_status
printf '%s\n' "$S34_END" | "$B" grep -Eq '^20[0-9]{2}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z$' || die end_utc
host_identity || die host_identity
state_before=$(closed_s34) || die s34_not_exactly_closed
no_guest_process || die guest_not_quiescent
for control in pf gp movs dense privileged_gp divide_fault user_io; do
    select_control "$control" && seal "$CPU" "$CPU_BYTES" "$CPU_SHA" && [ -x "$CPU" ] || die cpu_seal
done
parent=$D/run-attempt-$$
"$B" mkdir "$parent" || die record_reuse
record=$parent
printf '%s\n' "$state_before" > "$record/s34.before"
printf 'source=%s\ntree=%s\nbuilder=%s\nbuilder_sha256=%s\nCPPFLAGS=-Iinclude -UNDEBUG %s\nLIBRARIES=x87-softfloat,softfloat\n' \
    "$SOURCE" "$SOURCE_TREE" "$BUILDER_COMMIT" "$BUILDER_SHA" "$CPU_FLAGS" > "$record/build-contract"
# AS64MiB + seven staged binaries capped at4MiB each +8MiB records/supervisor.
snapshot before || die snapshot
control_capacity "$record/before.meminfo" > "$record/admission.json" || die memory_admission 3
prepare_priority || die priority_setup
[ "$(closed_s34)" = "$state_before" ] && no_guest_process && host_identity || die changed_host
"$B" mkdir "$D/run-once" || die run_reuse
for control in pf gp movs dense privileged_gp divide_fault user_io; do
    record=$parent/$control
    "$B" mkdir "$record" || die record_reuse
    select_control "$control" && seal "$CPU" "$CPU_BYTES" "$CPU_SHA" || die cpu_seal
    [ "$(closed_s34)" = "$state_before" ] && no_guest_process && host_identity || die changed_host
    snapshot before || die snapshot
    control_capacity "$record/before.meminfo" > "$record/admission.json" || die memory_admission 3
    printf '%s %s %s\n' "$CPU" "$CPU_BYTES" "$CPU_SHA" > "$record/cpu-seal"
    (
        unset EXO_NATIVE_CAPTURE_DIR LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH QEMU_LOG QEMU_STRACE
        ulimit -c 0 && ulimit -s 2048 && ulimit -v 65536 && ulimit -t 30 && ulimit -f 256 || exit 2
        exec "$B" timeout -s TERM -k 2 60 "$CPU"
    ) < /dev/null > "$record/stdout" 2> "$record/stderr" &
    control_pid=$!
    printf '%s\n' "$control_pid" > "$record/control-pid"
    [ ! -r "/proc/$control_pid/stat" ] || "$B" cat "/proc/$control_pid/stat" > "$record/control-start.stat"
    wait "$control_pid"; status=$?
    printf '%s\n' "$status" > "$record/raw-status"
    snapshot after || die snapshot
    state_after=$(closed_s34) || die s34_identity_after
    printf '%s\n' "$state_after" > "$record/s34.after"
    [ "$state_after" = "$state_before" ] && no_guest_process && host_identity || die changed_host_after
    seal "$CPU" "$CPU_BYTES" "$CPU_SHA" || die cpu_changed_after
    control_success || die "${control}_control_failed" 3
    printf 'NATIVE08_CPU_CONTROL_PASS %s record=%s\n' "$control" "$record"
done
printf 'NATIVE08_ALL_CPU_CONTROLS_PASS record=%s kde_claimed=false\n' "$parent"
