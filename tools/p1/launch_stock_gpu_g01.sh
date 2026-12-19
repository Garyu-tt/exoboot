#!/p0/busybox sh
# G01: original Ubuntu kernel/modules + existing S30 diagnostic initramfs.
# Native09 is reused unchanged. No disk/COW/network/input endpoint is attached.
# Only a fresh RAM sample is written; S35 evidence/runtime/COW are preserved.
# Explicit invocation: plan | preflight RAW END_UTC | launch RAW END_UTC.
# Capture is mandatory but this script never sends SIGUSR2 or guest input.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g01-01
S=$D/sample-g01
S35_ROOT=/run/p0/p1-stock-amd64v1-s35-01
PREVIOUS=$S35_ROOT/sample-35
G=$S35_ROOT/runtime
R=$G/bin/linux_direct16
COW_MOUNT=$S35_ROOT/cow/tmpfs
P=/run/p0/p1-a6a743
E=$P/egl
V=$P/virgl
L=$E/lib/ld-linux-aarch64.so.1
K=$P/s30/vmlinuz-6.8.0-151-generic
I=$P/s30/initramfs-p1-stock-gpu-6.8.0-151.cpio.gz
LEGACY_INPUTS=$P/s30/native-runtime-v1-inputs.sha256
CAPTURE_DIR=$S/capture-01
PRESERVATION=$D/s35-preservation.json
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
S35_PID=24167
S35_START=14055166
S35_SUPERVISOR=23656
S35_START_UTC=2026-12-19T13:42:15Z
# Observed closure + verified off-device archive, never inferred from timeout.
S35_RAW=143
S35_END=2026-12-19T16:04:13Z
S35_SOURCE=df4adc4b074d9fbe96ec29cff298e11bec175c58
S35_SOURCE_TREE=c96942e46fef49eeeed87a64275fe843457df393
S35_RUNTIME_SHA=fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b
S35_MANIFEST_SHA=a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900
S35_LAUNCHER_SHA=811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583
S35_ARCHIVE_SHA=701d6f3956e24da4f293846a84de9fba7121cc08c6f676a9c3c9f5419f7f49f8
NATIVE09_AUDIT_SHA=fcaa70312e55b69e3c57b71c7fea55cc59b32193f5908fcb48a59d8d59b3810c
SUMS_SHA=016f220abd48b3f026d11079b8fe3791c7ed098532052d7ace81523dc487e0e1
KERNEL_SHA=fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be
INITRD_SHA=59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550
LOADER_SHA=de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b
LEGACY_SHA=177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539
PRESERVATION_BYTES=11800
PRESERVATION_SHA=cafd381af17645208a441e55c3a54db846bb988d1c6c49420f2d5797d279c16a
WALL_SECONDS=7200
MEMORY_OBSERVER_LIMIT=$(((WALL_SECONDS + 29) / 30 + 2))

die() { printf 'G01_REFUSED %s\n' "$1" >&2; exit "${2:-2}"; }

decimal() { case "$1" in ''|*[!0-9]*) return 1;; esac; }

canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }

owned() { owned_mode=$("$B" stat -c %a "$1") && [ "$("$B" stat -c %u "$1")" = 0 ] && [ "$((0$owned_mode & 0022))" -eq 0 ]; }

sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {print $1; n++} END {exit(n!=1)}'; }

private_dir() { [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }

regular() { [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" && owned "$1" && [ "$("$B" stat -c %h "$1")" = 1 ]; }

seal() { regular "$1" && [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]; }

starttime() { "$B" sed 's/.*) //' "$1" | "$B" awk 'NF>=20 {print $20; n++} END {exit(n!=1)}'; }

value() { regular "$1" && "$B" cat "$1"; }

canonical_uint() { decimal "$1" && case "$1" in 0|[1-9]*) ;; *) return 1;; esac; }

validate_closure_pins() {
    canonical_uint "$S35_RAW" && [ "${#S35_RAW}" -le 3 ] && [ "$S35_RAW" -le 255 ] || return 1
    case "$S35_END" in 20[0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:[0-9][0-9]Z) ;; *) return 1;; esac
}

s35_source_provenance() {
    regular "$R" && [ "$(sha "$R")" = "$S35_RUNTIME_SHA" ] &&
        regular "$PREVIOUS/launcher.sh" && [ "$(sha "$PREVIOUS/launcher.sh")" = "$S35_LAUNCHER_SHA" ] &&
        [ "$(value "$PREVIOUS/launcher.sha256")" = "$S35_LAUNCHER_SHA" ] &&
        regular "$PREVIOUS/runtime-manifest.json" && [ "$(sha "$PREVIOUS/runtime-manifest.json")" = "$S35_MANIFEST_SHA" ] || return 1
    "$B" grep -Fx "  \"skrillex_commit\": \"$S35_SOURCE\"," "$PREVIOUS/runtime-manifest.json" >/dev/null &&
        "$B" grep -Fx "  \"skrillex_tree\": \"$S35_SOURCE_TREE\"," "$PREVIOUS/runtime-manifest.json" >/dev/null || return 1
    regular "$PREVIOUS/final-inputs.sha256" || return 1
    # The pinned launcher writes these five hashes after guest completion.
    # Compare its complete record without re-reading the 682 MiB original base.
    printf '%s  %s\n' \
        "$S35_RUNTIME_SHA" "$R" \
        de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b /run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1 \
        fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be /run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic \
        fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874 /run/p0/p1-stock-amd64v1-s32-01/initrd.img \
        91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f /run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz |
        "$B" cmp -s - "$PREVIOUS/final-inputs.sha256"
}

cow_ready() {
    [ -d "$COW_MOUNT" ] && [ ! -L "$COW_MOUNT" ] &&
        [ "$("$B" readlink -f "$COW_MOUNT")" = "$COW_MOUNT" ] &&
        [ "$("$B" stat -c '%u:%a' "$COW_MOUNT")" = 0:700 ] &&
        [ "$("$B" stat -f -c '%t:%s:%b' "$COW_MOUNT")" = 1021994:4096:32768 ] &&
        [ "$("$B" stat -c '%d:%i' "$COW_MOUNT")" = "$(value "$PREVIOUS/cow-mount.inode")" ] || return 1
    "$B" awk -v target="$COW_MOUNT" '
        $2==target {
            found++; if($3!="tmpfs") bad=1
            count=split($4,a,","); for(i=1;i<=count;i++) option[a[i]]=1
            if(!option["rw"] || !option["nosuid"] || !option["nodev"] || !option["noexec"]) bad=1
        }
        END {exit(found!=1 || bad)}' /proc/mounts
}

closed_s35() {
    private_dir "$S35_ROOT" && private_dir "$PREVIOUS" && [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
        [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
        [ "$(value "$PREVIOUS/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$PREVIOUS/start.utc")" = "$S35_START_UTC" ] &&
        [ "$(value "$PREVIOUS/raw-status")" = "$S35_RAW" ] && [ "$(value "$PREVIOUS/end.utc")" = "$S35_END" ] &&
        [ "$(value "$PREVIOUS/runner-pid")" = "$S35_PID" ] &&
        regular "$PREVIOUS/runner-start.stat" &&
        [ "$("$B" awk '{print $1}' "$PREVIOUS/runner-start.stat")" = "$S35_PID" ] &&
        [ "$("$B" sed 's/.*) //' "$PREVIOUS/runner-start.stat" | "$B" awk '{print $20}')" = "$S35_START" ] || return 1
    [ "$(value "$PREVIOUS/supervisor-pid")" = "$S35_SUPERVISOR" ] || return 1
    owner_state=
    for name in runner-pid supervisor-pid memory-observer.pid launcher-pid; do
        pid=$(value "$PREVIOUS/$name") || return 1
        canonical_uint "$pid" && [ "${#pid}" -le 10 ] && [ "$pid" -gt 1 ] || return 1
        [ ! -e "/proc/$pid" ] || return 1
        owner_state="$owner_state $name=$pid"
    done
    regular "$PREVIOUS/completion.json" && regular "$PREVIOUS/supervisor.stdout" &&
        printf '{"schema":"p1-s35-completion-v1","runner_raw_status":%s,"guest_acceptance_claimed":false,"kde_claimed":false,"frame_evidence":"raw native-presenter producer/consumer lines in runner.log"}\n' "$S35_RAW" |
            "$B" cmp -s - "$PREVIOUS/completion.json" &&
        "$B" grep -Fx "S35_COMPLETE raw_status=$S35_RAW" "$PREVIOUS/supervisor.stdout" >/dev/null &&
        s35_source_provenance && cow_ready || return 1
    printf 'closed status=%s end=%s%s\n' "$S35_RAW" "$S35_END" "$owner_state"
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

# Shared immutable inputs may have accepted hard links; private records may not.
input_file() { [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" && owned "$1"; }
input_seal() { input_file "$1" && [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]; }
preserved_s35() {
    seal "$PRESERVATION" "$PRESERVATION_BYTES" "$PRESERVATION_SHA" &&
        seal "$S35_ROOT/export-final-01/s35-final-01.tar.gz" 700814 "$S35_ARCHIVE_SHA" &&
        [ "$(value "$S35_ROOT/export-final-01/tar.status")" = 0 ] &&
        [ "$(value "$S35_ROOT/export-final-01/gzip.status")" = 0 ]
}
inputs_ready() {
    canonical "$G" && canonical "$G/bin" && canonical "$G/lib" &&
        input_seal "$R" 602544 "$S35_RUNTIME_SHA" && [ -x "$R" ] &&
        input_seal "$G/MANIFEST.json" 318711 "$S35_MANIFEST_SHA" &&
        input_seal "$G/SHA256SUMS" 2129 "$SUMS_SHA" || return 1
    (cd "$G" && "$B" sha256sum -c SHA256SUMS) || return 1
    for pair in libatomic.so.1:libatomic.so.1.2.0 libglib-2.0.so.0:libglib-2.0.so.0.8400.4 libpcre2-8.so.0:libpcre2-8.so.0.14.0 libslirp.so.0:libslirp.so.0.4.0; do
        link=${pair%%:*} target=${pair#*:}
        [ -L "$G/lib/$link" ] && [ "$("$B" readlink "$G/lib/$link")" = "$target" ] &&
            [ "$("$B" readlink -f "$G/lib/$link")" = "$G/lib/$target" ] || return 1
    done
    input_file "$LEGACY_INPUTS" && [ "$(sha "$LEGACY_INPUTS")" = "$LEGACY_SHA" ] &&
        "$B" sha256sum -c "$LEGACY_INPUTS" || return 1
    input_file "$L" && [ -x "$L" ] && [ "$(sha "$L")" = "$LOADER_SHA" ] &&
        input_seal "$K" 15128968 "$KERNEL_SHA" && input_seal "$I" 3896968 "$INITRD_SHA"
}
capacity() {
    # Same native09 envelopes, with no new base/COW allocation. Existing S35
    # COW and all staged inputs remain charged to MemFree; none receives credit.
    # Peak = 1536 guest + 8 backend + max(280 startup,24 steady+256 GPU)
    #        +128 host +8 capture +8 new evidence =1968 MiB above free CMA.
    "$B" awk '
        $1=="MemFree:" || $1=="CmaFree:" || $1=="SwapTotal:" {
            if(NF!=3 || $2!~/^[0-9]+$/ || length($2)>10 || $3!="kB" || seen[$1]++) bad=1
            value[$1]=$2
        }
        END {
            if(bad || seen["MemFree:"]!=1 || seen["CmaFree:"]!=1 || seen["SwapTotal:"]!=1 ||
               value["SwapTotal:"]!=0 || value["CmaFree:"]>value["MemFree:"]) {print "invalid memory snapshot";exit 2}
            available=(value["MemFree:"]-value["CmaFree:"])*1024
            peak=1968*1048576; remaining=available-peak
            printf "{\"schema\":\"p1-g01-memory-v1\",\"general_free_bytes\":%.0f,\"guest_bytes\":1610612736,\"backend_bytes\":8388608,\"startup_runtime_bytes\":293601280,\"steady_runtime_bytes\":25165824,\"gpu_shadow_bytes\":268435456,\"host_reserve_bytes\":134217728,\"capture_reserve_bytes\":8388608,\"records_reserve_bytes\":8388608,\"new_cow_bytes\":0,\"resident_credit_bytes\":0,\"peak_additional_required_bytes\":%.0f,\"remaining_bytes\":%.0f}\n",available,peak,remaining
            exit(remaining<0?3:0)
        }' "$1"
}
snapshot() {
    "$B" cat /proc/meminfo > "$1.meminfo" &&
        "$B" cat /proc/mounts > "$1.mounts" &&
        "$B" cat /proc/uptime > "$1.uptime" &&
        "$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$1.utc"
}
admission() {
    host_identity && no_guest_process && [ "$(closed_s35)" = "$state_before" ] && preserved_s35 || return 2
    snapshot "$1/host" || return 2
    capacity "$1/host.meminfo" > "$1/memory.json"
    status=$?; printf '%s\n' "$status" > "$1/memory.status" || return 2
    return "$status"
}
memory_observer() {
    exec 8>&-
    count=0
    printf 'uptime_seconds\tpid\tstarttime\tMemFree_KiB\tCmaFree_KiB\tVmRSS_KiB\tVmHWM_KiB\tVmSize_KiB\n'
    while [ "$count" -lt "$MEMORY_OBSERVER_LIMIT" ] && [ ! -f "$S/raw-status" ]; do
        [ "$(starttime "/proc/$runner_pid/stat" 2>/dev/null)" = "$runner_start" ] || break
        now=$("$B" cut -d ' ' -f 1 /proc/uptime) || break
        "$B" awk -v uptime="$now" -v pid="$runner_pid" -v start="$runner_start" '
            $1=="MemFree:" {free=$2} $1=="CmaFree:" {cma=$2}
            $1=="VmRSS:" {rss=$2} $1=="VmHWM:" {hwm=$2} $1=="VmSize:" {size=$2}
            END {printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n",uptime,pid,start,free,cma,rss,hwm,size}
        ' /proc/meminfo "/proc/$runner_pid/status" || break
        count=$((count + 1))
        "$B" sleep 30
    done
}
runner() {
    set -- "$L" --inhibit-cache --library-path "$G/lib:$V/lib:$E/lib" "$R" \
        "$K" "$I" 1536 8000000000 native \
        --extended-boot-budget --max-calls=1100000 --progress=4000000 \
        --profile16 --serial-stdin --rtc-host --native-kernel-zstd \
        --rng-seed-host --runtime-stats --code-fingerprint \
        --gpu-virgl=gl --gpu-output=720x1280:90 \
        --cmdline='console=tty0 console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable fbcon=nodefer'
    if [ "$mode" = plan ]; then
        printf 'G01_PLAN unchanged_native09 profile16=1536 wall_seconds=%s capture=%s reserve_above_cma_mib=1968 previous_raw=%s previous_end=%s guest_pixel_claimed=false\n' "$WALL_SECONDS" "$CAPTURE_DIR" "$S35_RAW" "$S35_END" >&2
        printf '%s\n' "$@"; return
    fi
    printf '%s\0' "$@" > "$S/argv.nul" && printf '%s\n' "$@" > "$S/argv.txt" || die argv_record
    unset LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_LOADER_DRIVER_OVERRIDE LIBGL_DRIVERS_PATH EXO_NATIVE_CAPTURE_DIR
    private_dir "$CAPTURE_DIR" || die capture_directory
    export EXO_NATIVE_CAPTURE_DIR="$CAPTURE_DIR"
    export __EGL_VENDOR_LIBRARY_FILENAMES="$E/nvidia.json"
    printf '__EGL_VENDOR_LIBRARY_FILENAMES=%s\nEXO_NATIVE_CAPTURE_DIR=%s\n' "$__EGL_VENDOR_LIBRARY_FILENAMES" "$EXO_NATIVE_CAPTURE_DIR" > "$S/environment.txt" || die environment_record
    printf '%s\n' 'wall_seconds=7200 kill_grace_seconds=5 ram_mib=1536 retired_limit=8000000000 max_calls=1100000 clock_mode=retired new_cow_bytes=0' > "$S/limits.txt" || die limits_record
    ulimit -c 0 || die core_limit
    "$B" mkfifo "$S/input" || die fifo
    exec 8<>"$S/input" || die fifo_open
    snapshot "$S/start" || die start_snapshot
    "$B" timeout -s TERM -k 5 "$WALL_SECONDS" "$@" < "$S/input" 8>&- > "$S/serial.log" 2> "$S/runner.log" &
    runner_pid=$!
    printf '%s\n' "$runner_pid" > "$S/runner-pid"
    monitor_pid=''
    if [ -r "/proc/$runner_pid/stat" ]; then
        "$B" cat "/proc/$runner_pid/stat" > "$S/runner-start.stat"
        runner_start=$(starttime "$S/runner-start.stat")
        if decimal "$runner_start" && [ "$runner_start" -gt 0 ]; then
            memory_observer > "$S/memory-samples.tsv" 2> "$S/memory-observer.stderr" &
            monitor_pid=$!
            printf '%s\n' "$monitor_pid" > "$S/memory-observer.pid"
        fi
    fi
    "$B" sleep 1
    if [ -r "/proc/$runner_pid/cmdline" ]; then
        "$B" head -c 65536 "/proc/$runner_pid/cmdline" > "$S/runner.cmdline"
        "$B" head -c 1048576 "/proc/$runner_pid/maps" > "$S/runner.maps"
        "$B" cat "/proc/$runner_pid/status" > "$S/runner.status"
    fi
    wait "$runner_pid"
    raw_status=$?
    snapshot "$S/end" || die end_snapshot
    printf '%s\n' "$raw_status" > "$S/raw-status.tmp" && "$B" mv "$S/raw-status.tmp" "$S/raw-status" || die status_publish
    exec 8>&-
    "$B" grep -E '^(native-presenter |virtio-gpu |gpu-virgl |runtime-stats |progress |stop=|guest-code-fingerprint )' "$S/runner.log" > "$S/frame-counters.log" || :
    "$B" sha256sum "$R" "$L" "$K" "$I" > "$S/final-inputs.sha256" || die final_hash
    printf '{"schema":"p1-g01-completion-v1","runner_raw_status":%s,"guest_pixel_claimed":false,"physical_panel_claimed":false,"kde_claimed":false,"frame_evidence":"raw nonzero-resource producer/consumer, capture and physical photo require independent review"}\n' "$raw_status" > "$S/completion.json" || die completion_record
    [ -z "$monitor_pid" ] || wait "$monitor_pid"
    printf 'G01_COMPLETE raw_status=%s\n' "$raw_status"
    return "$raw_status"
}

[ "$#" -ge 1 ] || die arguments
mode=$1
case "$mode" in
plan) [ "$#" -eq 1 ] || die arguments; runner; exit;;
preflight|launch|_supervise) [ "$#" -eq 3 ] || die arguments;;
*) die mode;;
esac
# Pure built-ins first: unresolved/out-of-session outcomes cannot touch hardware.
validate_closure_pins || die s35_outcome_unresolved
[ "$2" = "$S35_RAW" ] && [ "$3" = "$S35_END" ] || die s35_outcome_argument
host_identity || die host_identity
state_before=$(closed_s35) || die s35_not_closed
no_guest_process || die guest_not_quiescent
preserved_s35 || die s35_not_preserved
case "$mode" in
preflight)
    [ ! -e "$S" ] && [ ! -L "$S" ] || die sample_exists
    inputs_ready || die input_seal
    attempt=$D/preflight-$$
    "$B" mkdir "$attempt" || die preflight_reuse
    admission "$attempt"; status=$?
    "$B" cat "$attempt/memory.json"
    exit "$status";;
launch)
    [ ! -e "$S" ] && [ ! -L "$S" ] || die sample_exists
    inputs_ready || die input_seal
    attempt=$D/launch-admission-$$
    "$B" mkdir "$attempt" || die admission_reuse
    admission "$attempt" || die memory_admission 3
    # Atomic once-only sample is never removed. An uncertain launch is inspected.
    "$B" mkdir "$S" || die launch_reuse
    "$B" cp "$0" "$S/launcher.sh" && "$B" chmod 700 "$S/launcher.sh" || die launcher_copy
    sha "$S/launcher.sh" > "$S/launcher.sha256" || die launcher_seal
    printf '%s\n' "$BOOT" > "$S/host-boot-id" && printf '%s\n' "$state_before" > "$S/previous-state" || die identity_record
    printf 'source=%s\ntree=%s\nruntime_sha256=%s\nfull_audit_sha256=%s\n' "$S35_SOURCE" "$S35_SOURCE_TREE" "$S35_RUNTIME_SHA" "$NATIVE09_AUDIT_SHA" > "$S/build-contract" || die build_record
    "$B" cp "$G/MANIFEST.json" "$S/runtime-manifest.json" && "$B" cp "$PRESERVATION" "$S/previous-preservation.json" || die evidence_copy
    printf '%s\n' "$attempt" > "$S/parent-admission-record" || die admission_record
    (trap '' HUP; exec 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; exec "$B" setsid "$B" sh "$S/launcher.sh" _supervise "$S35_RAW" "$S35_END") \
        < /dev/null > "$S/supervisor.stdout" 2> "$S/supervisor.stderr" &
    printf '%s\n' "$!" > "$S/launcher-pid"
    printf 'G01_DETACHED launcher_pid=%s sample=%s guest_pixel_claimed=false\n' "$(value "$S/launcher-pid")" "$S";;
_supervise)
    trap '' HUP
    private_dir "$S" && [ "$0" = "$S/launcher.sh" ] &&
        [ "$(sha "$0")" = "$(value "$S/launcher.sha256")" ] &&
        [ "$(value "$S/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S/previous-state")" = "$state_before" ] || die child_seal
    "$B" mkdir "$S/supervisor-once" || die child_reuse
    "$B" sed 's/.*) //' "/proc/$$/stat" > "$S/supervisor.stat-tail" || die supervisor_stat
    [ "$("$B" awk '{print $4}' "$S/supervisor.stat-tail")" = "$$" ] &&
        [ "$("$B" awk '{print $5}' "$S/supervisor.stat-tail")" = 0 ] &&
        [ "$("$B" readlink "/proc/$$/fd/0")" = /dev/null ] || die attached_child
    printf '%s\n' "$$" > "$S/supervisor-pid" && "$B" cat "/proc/$$/stat" > "$S/supervisor.stat" && "$B" ls -l "/proc/$$/fd" > "$S/supervisor.fds" || die supervisor_record
    inputs_ready || die changed_inputs
    "$B" mkdir "$S/final-admission" || die admission_reuse
    admission "$S/final-admission" || die final_memory_admission 3
    [ ! -e "$CAPTURE_DIR" ] && [ ! -L "$CAPTURE_DIR" ] || die capture_reuse
    "$B" mkdir -m 700 "$CAPTURE_DIR" && private_dir "$CAPTURE_DIR" || die capture_directory
    runner
    exit "$?";;
esac
