#!/p0/busybox sh
# One bounded experimental AMD64-v1 stock attempt on the accepted RAM host.
# Coordinator stages the immutable inputs. This script never transfers files,
# changes USB/network configuration, writes SD, or sends guest input.
# Modes: plan | prestage | launch, optionally --capture-once.
# The optional mode configures one capture; it never sends SIGUSR2.
# _supervise is the sealed detached child.
# Explicit proc/sample globs below are part of the quiescence check.
set -u
umask 077
# Only the explicit launcher option may configure capture.
unset EXO_NATIVE_CAPTURE_DIR
B=/p0/busybox
D=/run/p0/p1-stock-amd64v1-s35-01
P=/run/p0/p1-a6a743
S=$D/sample-35
G=$D/runtime
PACKAGE=$D/integrated-runtime-arm64-addon.tar.gz
E=$P/egl
V=$P/virgl
R=$G/bin/linux_direct16
L=$E/lib/ld-linux-aarch64.so.1
K=$P/s30/vmlinuz-6.8.0-151-generic
# Reuse the expanded original-archive input; keep S32 evidence and files intact.
I=/run/p0/p1-stock-amd64v1-s32-01/initrd.img
PREVIOUS=/run/p0/p1-stock-amd64v1-s34-01/sample-34
PREVIOUS_RUNNER=31202
PREVIOUS_STARTTIME=8978916
PREVIOUS_START_UTC=2026-12-18T23:36:13Z
# Observed natural S34 closure. Revalidate its exact records and absence of
# every recorded owner before any admission record or new sample is created.
PREVIOUS_STATUS=3
PREVIOUS_END=2026-12-19T02:08:47Z
# Reuse the verified, resident read-only S31 base; never stage another copy.
BASE_MOUNT=/run/p0/p1-proshka-s31-01/base
BASE=$BASE_MOUNT/ubuntu-desktop.skrz
COW_MOUNT=$D/cow/tmpfs
COW=$COW_MOUNT/root.cow
CAPTURE_DIR=$S/capture-01
# Always reserve this extra amount, including when capture is disabled.
CAPTURE_RESERVE_MIB=8
GATE=$D/admission.awk
LEGACY_INPUTS=$P/s30/native-runtime-v1-inputs.sha256
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
# Only the coordinator may replace these after auditing the native09 build.
# Keep the dense two-way cache/native presenter within the unchanged 8 MiB
# backend budget. Allocation includes the retained package, page-rounded
# extracted regular members and the unchanged 4 MiB work allowance.
SOURCE=df4adc4b074d9fbe96ec29cff298e11bec175c58
SOURCE_TREE=c96942e46fef49eeeed87a64275fe843457df393
RUNTIME_SHA=fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b
MANIFEST_SHA=a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900
SUMS_SHA=016f220abd48b3f026d11079b8fe3791c7ed098532052d7ace81523dc487e0e1
PACKAGE_SHA=278c65edcb655ac17908334469bb48de0625dbfa62116edc37cc10dce8516093
TRANSFER_ALLOCATION_BYTES=21536768
GATE_SHA=c297e59ab24a1f58d439f27837ccaf947a7b6828dd6d698185d22d4d2dd1a449
BASE_SHA=91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f
INITRD_SHA=fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874
KERNEL_SHA=fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be
LOADER_SHA=de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b

die() { printf 'S35_REFUSED %s\n' "$1" >&2; exit "${2:-2}"; }
decimal() { case "$1" in ''|*[!0-9]*) return 1;; esac; }
hex64() { [ "${#1}" -eq 64 ] && case "$1" in *[!0-9a-f]*) false;; *) true;; esac; }
hex40() { [ "${#1}" -eq 40 ] && case "$1" in *[!0-9a-f]*) false;; *) true;; esac; }
runtime_pins_resolved() {
    hex40 "$SOURCE" && hex40 "$SOURCE_TREE" || return 1
    for seal in "$RUNTIME_SHA" "$MANIFEST_SHA" "$SUMS_SHA" "$PACKAGE_SHA"; do hex64 "$seal" || return 1; done
    decimal "$TRANSFER_ALLOCATION_BYTES" && [ "$TRANSFER_ALLOCATION_BYTES" -gt 0 ] &&
        [ "$TRANSFER_ALLOCATION_BYTES" -le 33554432 ]
}
previous_pins_resolved() {
    decimal "$PREVIOUS_STATUS" && [ "${#PREVIOUS_STATUS}" -le 3 ] &&
        [ "$PREVIOUS_STATUS" -le 255 ] &&
        decimal "$PREVIOUS_STARTTIME" && [ "$PREVIOUS_STARTTIME" -gt 0 ] || return 1
    case "$PREVIOUS_END" in
        20[0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:[0-9][0-9]Z) ;;
        *) return 1;;
    esac
}
value() { [ -f "$1" ] && [ ! -L "$1" ] && "$B" cat "$1"; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {print $1; seen++} END {exit(seen!=1)}'; }
canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }
private_dir() {
    [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" &&
        [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]
}
regular() { [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1"; }
file_seal() {
    regular "$1" && [ "$("$B" stat -c %u "$1")" = 0 ] &&
        [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]
}
base_identity() { "$B" stat -c '%d:%i:%s:%b:%Y:%Z' "$BASE"; }
tmpfs_mount() {
    private_dir "$1" && [ "$("$B" stat -f -c '%t:%s:%b' "$1")" = "1021994:4096:$2" ] || return 1
    "$B" awk -v target="$1" -v access="$3" '
        $2 == target {
            found++; if ($3 != "tmpfs") bad=1
            count=split($4,a,","); for(i=1;i<=count;i++) option[a[i]]=1
            if (!option[access] || !option["nosuid"] || !option["nodev"] || !option["noexec"]) bad=1
        }
        END {exit(found!=1 || bad)}' /proc/mounts
}
host_identity() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
        [ "$(value /proc/sys/kernel/random/boot_id)" = "$BOOT" ] && private_dir "$D" || return 1
    case "$("$B" stat -f -c %t "$D")" in 858458f6|1021994) ;; *) return 1;; esac
    "$B" od -An -w16 -tu8 /proc/self/auxv | "$B" awk '$1==6 {if($2==4096) good++; else bad=1} END {exit(good!=1 || bad)}' || return 1
    regular "$GATE" && [ "$(sha "$GATE")" = "$GATE_SHA" ]
}
previous_sample_complete() {
    # The observed S34 outcome and all closed owners are required before any
    # admission record, sample, COW or detached supervisor may be created.
    previous_pins_resolved || return 1
    private_dir "$PREVIOUS" &&
        [ "$(value "$PREVIOUS/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$PREVIOUS/start.utc")" = "$PREVIOUS_START_UTC" ] &&
        [ "$(value "$PREVIOUS/raw-status")" = "$PREVIOUS_STATUS" ] &&
        [ "$(value "$PREVIOUS/end.utc")" = "$PREVIOUS_END" ] &&
        [ "$(value "$PREVIOUS/runner-pid")" = "$PREVIOUS_RUNNER" ] &&
        regular "$PREVIOUS/runner-start.stat" &&
        [ "$("$B" awk '{print $1}' "$PREVIOUS/runner-start.stat")" = "$PREVIOUS_RUNNER" ] &&
        [ "$("$B" sed 's/.*) //' "$PREVIOUS/runner-start.stat" | "$B" awk '{print $20}')" = "$PREVIOUS_STARTTIME" ] &&
        regular "$PREVIOUS/completion.json" && regular "$PREVIOUS/supervisor.stdout" &&
        printf '{"schema":"p1-s34-completion-v1","runner_raw_status":%s,"guest_acceptance_claimed":false,"kde_claimed":false,"frame_evidence":"raw native-presenter producer/consumer lines in runner.log"}\n' "$PREVIOUS_STATUS" |
            "$B" cmp -s - "$PREVIOUS/completion.json" &&
        "$B" grep -Fx "S34_COMPLETE raw_status=$PREVIOUS_STATUS" "$PREVIOUS/supervisor.stdout" >/dev/null || return 1
    for name in runner-pid supervisor-pid memory-observer.pid launcher-pid; do
        owner=$(value "$PREVIOUS/$name") || return 1
        decimal "$owner" && [ "${#owner}" -le 10 ] && [ "$owner" -gt 1 ] &&
            [ ! -e "/proc/$owner" ] || return 1
    done
}
quiescent() {
    previous_sample_complete || return 1
    [ "$(value /run/p0/sample-30/host-boot-id)" = "$BOOT" ] || return 1
    old_status=$(value /run/p0/sample-30/raw-status) || return 1
    decimal "$old_status" && [ "$old_status" -le 255 ] || return 1
    # Conservatively refuse a reused recorded PID, as the accepted NCM guard does.
    for record in /run/p0/sample-*/runner-pid /run/p0/p1-*/sample-*/runner-pid; do
        [ -e "$record" ] || continue
        pid=$(value "$record") || return 1
        decimal "$pid" && [ "$pid" -gt 1 ] && [ ! -e "/proc/$pid" ] || return 1
    done
    for command in /proc/[0-9]*/cmdline; do
        [ -r "$command" ] || continue
        if "$B" tr '\000' '\n' < "$command" 2>/dev/null | "$B" grep -Eq '(^|/)(linux_direct16|ld16-fixed-replay[^/]*|ld16-reference[^/]*|linux-replay)$'; then return 1; fi
    done
}
base_ready() {
    tmpfs_mount "$BASE_MOUNT" 180224 ro && file_seal "$BASE" 682305938 "$BASE_SHA" || return 1
    # Exact inode and residency independently observed on this boot after delivery.
    [ "$("$B" stat -c '%d:%i:%b:%h' "$BASE")" = 19:37783:1332632:1 ] || return 1
    file_mode=$("$B" stat -c %a "$BASE") || return 1
    case "$file_mode" in ''|*[!0-7]*) return 1;; esac
    [ "$((0$file_mode & 0222))" -eq 0 ]
}
inputs_ready() {
    # Observed physical Switch Lite inputs. Refuse renumbering rather than
    # silently binding a power key, audio switch or unrelated device.
    [ -c /dev/input/event3 ] && [ -c /dev/input/event6 ] &&
        [ "$(value /sys/class/input/event3/device/name)" = touchscreen ] &&
        [ "$(value /sys/class/input/event6/device/name)" = 'Nintendo Switch Lite Gamepad' ] || return 1
    runtime_pins_resolved || return 1
    regular "$PACKAGE" && [ "$(sha "$PACKAGE")" = "$PACKAGE_SHA" ] || return 1
    canonical "$G" && canonical "$G/bin" && canonical "$G/lib" || return 1
    regular "$R" && [ -x "$R" ] && [ "$(sha "$R")" = "$RUNTIME_SHA" ] || return 1
    regular "$G/MANIFEST.json" && [ "$(sha "$G/MANIFEST.json")" = "$MANIFEST_SHA" ] || return 1
    "$B" grep -Fx "  \"skrillex_commit\": \"$SOURCE\"," "$G/MANIFEST.json" >/dev/null &&
        "$B" grep -Fx "  \"skrillex_tree\": \"$SOURCE_TREE\"," "$G/MANIFEST.json" >/dev/null || return 1
    regular "$G/SHA256SUMS" && [ "$(sha "$G/SHA256SUMS")" = "$SUMS_SHA" ] || return 1
    (cd "$G" && "$B" sha256sum -c SHA256SUMS) || return 1
    for pair in libatomic.so.1:libatomic.so.1.2.0 libglib-2.0.so.0:libglib-2.0.so.0.8400.4 libpcre2-8.so.0:libpcre2-8.so.0.14.0 libslirp.so.0:libslirp.so.0.4.0; do
        link=${pair%%:*} target=${pair#*:}
        [ -L "$G/lib/$link" ] && [ "$("$B" readlink "$G/lib/$link")" = "$target" ] &&
            [ "$("$B" readlink -f "$G/lib/$link")" = "$G/lib/$target" ] || return 1
    done
    # Preserve the accepted complete S30 EGL/VirGL/loader dependency chain.
    regular "$LEGACY_INPUTS" && [ "$(sha "$LEGACY_INPUTS")" = 177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539 ] || return 1
    "$B" sha256sum -c "$LEGACY_INPUTS" || return 1
    regular "$L" && [ -x "$L" ] && [ "$(sha "$L")" = "$LOADER_SHA" ] &&
        file_seal "$K" 15128968 "$KERNEL_SHA" && file_seal "$I" 38792704 "$INITRD_SHA" && base_ready
}
capacity() {
    phase=$1 record_dir=$2
    # Revalidate immediately before admission, including the detached child's
    # final check; input hashing can take time after host_identity().
    regular "$GATE" && [ "$(sha "$GATE")" = "$GATE_SHA" ] || return 2
    runtime_pins_resolved || return 2
    [ "$CAPTURE_RESERVE_MIB" -eq 8 ] || return 2
    case "$phase" in
        prestage) reserve=$((128 + CAPTURE_RESERVE_MIB + 32));;
        poststage) reserve=$((128 + CAPTURE_RESERVE_MIB));;
        *) return 2;;
    esac
    # S35 prestage concerns only the remaining transfer. The base is already
    # charged to MemFree, so both modes use the gate's poststage residency model.
    # The original expanded initrd is reused in place. The only new transfer
    # is the pinned runtime archive, its extracted files and control records.
    # Verified page-rounded bytes plus 4 MiB working/control allowance must
    # fit 32 MiB; retain it and the separate 8 MiB capture allowance above
    # the unchanged 128 MiB host reserve. Core/guest/COW/GPU budgets stay fixed.
    before=$(base_identity) || return 2
    blocks=$("$B" stat -c %b "$BASE") || return 2
    decimal "$blocks" || return 2
    resident=$((blocks * 512))
    printf '%s\n' "$phase" > "$record_dir/requested-phase" || return 2
    printf '%s\n' "$TRANSFER_ALLOCATION_BYTES" > "$record_dir/transfer-allocation.bytes" || return 2
    printf '%s\n' "$((CAPTURE_RESERVE_MIB * 1048576))" > "$record_dir/capture-reserve.bytes" || return 2
    printf '%s\n' "$capture_requested" > "$record_dir/capture-requested" || return 2
    printf '%s\n' "$before" > "$record_dir/base-identity.before" || return 2
    "$B" cat /proc/meminfo > "$record_dir/meminfo" || return 2
    "$B" cat /proc/mounts > "$record_dir/mounts" || return 2
    regular "$GATE" && [ "$(sha "$GATE")" = "$GATE_SHA" ] || return 2
    "$B" awk -v phase=poststage -v base_bytes=682305938 -v base_resident_bytes="$resident" \
        -v guest_mib=1536 -v cow_cap_mib=128 -v backend_mib=8 \
        -v startup_runtime_bytes=293601280 -v steady_runtime_bytes=25165824 \
        -v gpu_shadow_mib=256 -v host_reserve_mib="$reserve" -f "$GATE" \
        "$record_dir/meminfo" > "$record_dir/memory.json"
    status=$?; printf '%s\n' "$status" > "$record_dir/memory.status"
    after=$(base_identity) || return 2
    printf '%s\n' "$after" > "$record_dir/base-identity.after" || return 2
    [ "$after" = "$before" ] || return 2
    return "$status"
}
snapshot() {
    "$B" cat /proc/uptime > "$S/$1.uptime"
    "$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$S/$1.utc"
    "$B" cat /proc/meminfo > "$S/$1.meminfo"
    "$B" cat /proc/mounts > "$S/$1.mounts"
}
memory_observer() {
    exec 8>&-
    count=0
    printf 'uptime_seconds\tpid\tstarttime\tMemFree_KiB\tCmaFree_KiB\tVmRSS_KiB\tVmHWM_KiB\tVmSize_KiB\n'
    while [ "$count" -lt 242 ] && [ ! -f "$S/raw-status" ]; do
        [ "$("$B" sed 's/.*) //' "/proc/$runner_pid/stat" 2>/dev/null | "$B" awk '{print $20}')" = "$runner_start" ] || break
        now=$("$B" cut -d ' ' -f 1 /proc/uptime) || break
        "$B" awk -v uptime="$now" -v pid="$runner_pid" -v start="$runner_start" '
            $1=="MemFree:" {free=$2} $1=="CmaFree:" {cma=$2}
            $1=="VmRSS:" {rss=$2} $1=="VmHWM:" {hwm=$2} $1=="VmSize:" {size=$2}
            END {printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n", uptime,pid,start,free,cma,rss,hwm,size}
        ' /proc/meminfo "/proc/$runner_pid/status" || break
        count=$((count + 1))
        "$B" sleep 30
    done
}
runner() {
    # Retain S34's retired-instruction clock and original guest argv so the
    # native09 comparison changes only the qualified runtime and new COW.
    set -- "$L" --inhibit-cache --library-path "$G/lib:$V/lib:$E/lib" "$R" \
        "$K" "$I" 1536 8000000000 native \
        --extended-boot-budget --max-calls=1100000 --progress=4000000 \
        --profile16 --serial-stdin --rtc-host --native-kernel-zstd \
        --rng-seed-host --runtime-stats --code-fingerprint --net-user \
        "--disk-zstd=$BASE" "--disk-cow=$COW" --disk-cow-limit-mib=128 \
        --gpu-virgl=gl --gpu-output=720x1280:90 \
        --input-evdev /dev/input/event3 --input-evdev /dev/input/event6 \
        --cmdline='console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 root=UUID=8f40a6a7-43c6-40df-8fe1-000000000002 ro rootwait systemd.unit=graphical.target nolapic noapic acpi=off hpet=disable'
    if [ "$mode" = plan ]; then
        planned_capture=unset
        [ "$capture_requested" -eq 0 ] || planned_capture=$CAPTURE_DIR
        planned_pins=unresolved
        if runtime_pins_resolved; then planned_pins=resolved; fi
        planned_predecessor=unresolved
        if previous_pins_resolved; then planned_predecessor=resolved; fi
        printf 'S35_PLAN runtime=native09 pins=%s clock_mode=retired wall_seconds=14400 capture=%s capture_reserve_mib=8 transfer_allocation_bytes=%s predecessor_pins=%s predecessor_status=%s predecessor_end=%s\n' \
            "$planned_pins" "$planned_capture" "$TRANSFER_ALLOCATION_BYTES" "$planned_predecessor" "$PREVIOUS_STATUS" "$PREVIOUS_END" >&2
        printf 'S35_BUILD source=%s tree=%s package_sha256=%s\n' "$SOURCE" "$SOURCE_TREE" "$PACKAGE_SHA" >&2
        printf '%s\n' "$@"; return
    fi
    printf '%s\0' "$@" > "$S/argv.nul"
    printf '%s\n' "$@" > "$S/argv.txt"
    unset LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_LOADER_DRIVER_OVERRIDE LIBGL_DRIVERS_PATH EXO_NATIVE_CAPTURE_DIR
    if [ "$capture_requested" -eq 1 ]; then
        private_dir "$CAPTURE_DIR" || die capture_directory
        export EXO_NATIVE_CAPTURE_DIR="$CAPTURE_DIR"
    fi
    export __EGL_VENDOR_LIBRARY_FILENAMES="$E/nvidia.json"
    printf '__EGL_VENDOR_LIBRARY_FILENAMES=%s\n' "$__EGL_VENDOR_LIBRARY_FILENAMES" > "$S/environment.txt"
    printf 'EXO_NATIVE_CAPTURE_DIR=%s\n' "${EXO_NATIVE_CAPTURE_DIR-unset}" >> "$S/environment.txt"
    printf '%s\n' 'wall_seconds=14400 kill_grace_seconds=5 ram_mib=1536 retired_limit=8000000000 max_calls=1100000 cow_cap_including_metadata_mib=128 clock_mode=retired' > "$S/limits.txt"
    ulimit -c 0
    "$B" mkfifo "$S/input" || die fifo
    exec 8<>"$S/input" || die fifo_open
    snapshot start
    "$B" timeout -s TERM -k 5 14400 "$@" < "$S/input" 8>&- > "$S/serial.log" 2> "$S/runner.log" &
    runner_pid=$!
    printf '%s\n' "$runner_pid" > "$S/runner-pid"
    monitor_pid=''
    if [ -r "/proc/$runner_pid/stat" ]; then
        "$B" cat "/proc/$runner_pid/stat" > "$S/runner-start.stat"
        runner_start=$("$B" sed 's/.*) //' "$S/runner-start.stat" | "$B" awk '{print $20}')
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
    snapshot end
    printf '%s\n' "$raw_status" > "$S/raw-status.tmp"
    "$B" mv "$S/raw-status.tmp" "$S/raw-status" || die status_publish
    exec 8>&-
    "$B" grep -E '^(native-presenter |virtio-gpu |virtio-blk |runtime-stats |progress |stop=|guest-code-fingerprint )' "$S/runner.log" > "$S/frame-counters.log" || :
    "$B" sha256sum "$R" "$L" "$K" "$I" "$BASE" > "$S/final-inputs.sha256"
    printf '{"schema":"p1-s35-completion-v1","runner_raw_status":%s,"guest_acceptance_claimed":false,"kde_claimed":false,"frame_evidence":"raw native-presenter producer/consumer lines in runner.log"}\n' "$raw_status" > "$S/completion.json"
    # Read-only observer stops on this exact runner's exit or the raw-status
    # publication. It has its own finite cap and may take at most one 30s tick.
    [ -z "$monitor_pid" ] || wait "$monitor_pid"
    printf 'S35_COMPLETE raw_status=%s\n' "$raw_status"
    return "$raw_status"
}

case "$#" in
    1) capture_requested=0;;
    2) [ "$2" = --capture-once ] || die arguments; capture_requested=1;;
    *) die arguments;;
esac
mode=$1
case "$mode" in plan) runner; exit;; prestage|launch|_supervise) ;; *) die mode;; esac
runtime_pins_resolved || die native09_pins_unresolved
previous_pins_resolved || die s34_outcome_unresolved
host_identity || die host_identity
quiescent || die guest_not_quiescent
case "$mode" in
prestage)
    # Only remaining files are staged here; K, I and the immutable base stay
    # in their accepted locations. No COW or sample may predate this attempt.
    [ ! -e "$S" ] && [ ! -L "$S" ] && [ ! -e "$D/cow" ] && [ ! -L "$D/cow" ] || die already_staged
    base_ready || die base_identity
    attempt=$D/prestage-$$
    "$B" mkdir "$attempt" || die prestage_reuse
    capacity prestage "$attempt"; result=$?
    "$B" cat "$attempt/memory.json"
    exit "$result"
    ;;
launch)
    [ ! -e "$S" ] && [ ! -L "$S" ] && [ ! -e "$D/cow" ] && [ ! -L "$D/cow" ] || die sample_or_cow_exists
    inputs_ready || die input_seal
    attempt=$D/poststage-$$
    "$B" mkdir "$attempt" || die poststage_reuse
    capacity poststage "$attempt" || die memory_admission 3
    # Atomic, never removed. Failed/uncertain launches require a fresh reviewed sample.
    "$B" mkdir "$S" || die launch_reuse
    "$B" cp "$0" "$S/launcher.sh" && "$B" chmod 700 "$S/launcher.sh" || die launcher_copy
    sha "$S/launcher.sh" > "$S/launcher.sha256" || die launcher_seal
    printf '%s\n' "$BOOT" > "$S/host-boot-id"
    printf '%s\n' "$PREVIOUS" > "$S/previous-sample"
    printf 'raw_status=%s end_utc=%s runner_pid=%s runner_starttime=%s start_utc=%s disposition=observed_closed_predecessor\n' \
        "$PREVIOUS_STATUS" "$PREVIOUS_END" "$PREVIOUS_RUNNER" "$PREVIOUS_STARTTIME" "$PREVIOUS_START_UTC" > "$S/previous-sample-admission"
    printf '%s\n' "$capture_requested" > "$S/capture-requested"
    printf 'source=%s\ntree=%s\npackage_sha256=%s\n' "$SOURCE" "$SOURCE_TREE" "$PACKAGE_SHA" > "$S/build-contract"
    "$B" cp "$G/MANIFEST.json" "$S/runtime-manifest.json" || die manifest_copy
    "$B" cp "$GATE" "$S/memory-admission.awk" || die gate_copy
    printf '%s\n' "$attempt" > "$S/parent-admission-record"
    set -- _supervise
    [ "$capture_requested" -eq 0 ] || set -- "$@" --capture-once
    (trap '' HUP; exec 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; exec "$B" setsid "$B" sh "$S/launcher.sh" "$@") \
        < /dev/null > "$S/supervisor.stdout" 2> "$S/supervisor.stderr" &
    printf '%s\n' "$!" > "$S/launcher-pid"
    printf 'S35_DETACHED launcher_pid=%s sample=%s guest_acceptance_claimed=false\n' "$(value "$S/launcher-pid")" "$S"
    ;;
_supervise)
    trap '' HUP
    private_dir "$S" && [ "$0" = "$S/launcher.sh" ] &&
        [ "$(sha "$0")" = "$(value "$S/launcher.sha256")" ] &&
        [ "$(value "$S/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S/capture-requested")" = "$capture_requested" ] || die child_seal
    "$B" mkdir "$S/supervisor-once" || die child_reuse
    "$B" sed 's/.*) //' "/proc/$$/stat" > "$S/supervisor.stat-tail"
    [ "$("$B" awk '{print $4}' "$S/supervisor.stat-tail")" = "$$" ] &&
        [ "$("$B" awk '{print $5}' "$S/supervisor.stat-tail")" = 0 ] &&
        [ "$("$B" readlink "/proc/$$/fd/0")" = /dev/null ] || die attached_child
    printf '%s\n' "$$" > "$S/supervisor-pid"
    "$B" cat "/proc/$$/stat" > "$S/supervisor.stat"
    "$B" ls -l "/proc/$$/fd" > "$S/supervisor.fds"
    [ ! -e "$D/cow" ] && [ ! -L "$D/cow" ] && inputs_ready || die changed_inputs
    "$B" mkdir "$S/final-admission" || die admission_reuse
    capacity poststage "$S/final-admission" || die final_memory_admission 3
    "$B" mkdir "$D/cow" "$COW_MOUNT" || die cow_directory
    "$B" mount -t tmpfs -o size=128m,mode=0700,nodev,nosuid,noexec p1-s35-cow "$COW_MOUNT" || die cow_mount
    tmpfs_mount "$COW_MOUNT" 32768 rw && [ ! -e "$COW" ] && [ ! -L "$COW" ] || die cow_mount_identity
    "$B" stat -c '%d:%i' "$COW_MOUNT" > "$S/cow-mount.inode"
    "$B" cat /proc/mounts > "$S/cow-mounted.mounts"
    if [ "$capture_requested" -eq 1 ]; then
        [ ! -e "$CAPTURE_DIR" ] && [ ! -L "$CAPTURE_DIR" ] || die capture_reuse
        "$B" mkdir -m 700 "$CAPTURE_DIR" && private_dir "$CAPTURE_DIR" || die capture_directory
    fi
    runner
    exit "$?"
    ;;
esac
