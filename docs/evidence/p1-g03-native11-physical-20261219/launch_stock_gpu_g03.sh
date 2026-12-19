#!/p0/busybox sh
# G03: original kernel and driver fixture; read-only stock Ubuntu disk;
# native11 binary + byte-identical verified native09 shared libraries.
# No COW, guest network, input forwarding, firmware or SD writes.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g03-01
S=$D/sample-g03
PRE=/run/p0/p1-stock-gpu-g02-01/sample-g02
ARCH=/run/p0/p1-stock-gpu-g02-01/export-final-02/g02-final-02.tar.gz
N=/run/p0/p1-native11-physical-01
G=/run/p0/p1-stock-amd64v1-s35-01/runtime
P=/run/p0/p1-a6a743
E=$P/egl
V=$P/virgl
L=$E/lib/ld-linux-aarch64.so.1
R=$N/linux_direct16
K=$P/s30/vmlinuz-6.8.0-151-generic
I=/run/p0/p1-stock-gpu-g02-01/initrd.cpio
BASE=/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz
LEGACY=$P/s30/native-runtime-v1-inputs.sha256
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
WALL=14400
die() { printf 'G03_REFUSED %s\n' "$1" >&2; exit 2; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2{print $1;n++}END{exit(n!=1)}'; }
val() { "$B" cat "$1"; }
canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }
sealed() {
    [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" &&
    [ "$("$B" stat -c '%u:%s' "$1")" = "0:$2" ] &&
    [ "$(sha "$1")" = "$3" ]
}
private_dir() { [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
no_guest() {
    for f in /proc/[0-9]*/cmdline; do
        [ -r "$f" ] || continue
        a=$("$B" tr '\000' '\n' < "$f" 2>/dev/null) || { [ ! -d "${f%/cmdline}" ] && continue; return 1; }
        printf '%s\n' "$a" | "$B" grep -Eq '(^|/)(linux_direct16|ld16-fixed-replay[^/]*|ld16-reference[^/]*|linux-replay)$'
        [ "$?" = 1 ] || return 1
    done
}
identity() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
    [ "$(val /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    private_dir "$D" && private_dir "$PRE" &&
    [ "$(val "$PRE/host-boot-id")" = "$BOOT" ] &&
    [ "$(val "$PRE/raw-status")" = 3 ] &&
    [ "$(val "$PRE/end.utc")" = 2026-12-19T19:33:18Z ] &&
    [ "$(val "$PRE/runner-pid")" = 19183 ] &&
    [ "$(val "$PRE/supervisor-pid")" = 18667 ] &&
    [ "$(val "$PRE/memory-observer.pid")" = 19190 ] &&
    [ "$(val "$PRE/launcher-pid")" = 18667 ] &&
    [ ! -e /proc/19183 ] && [ ! -e /proc/18667 ] && [ ! -e /proc/19190 ] &&
    private_dir "$N" && private_dir "$N/run-02" &&
    [ "$(val "$N/run-02/run.status")" = 0 ] &&
    sealed "$N/x64-sse-scalar-moves" 1129776 130c75ea318d30e46285714b51a0ef0ba8cfdba7e53f6c92823ea02f9bfd873e &&
    sealed "$N/run-02/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$N/run-02/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    no_guest
}
inputs() {
    sealed "$ARCH" 394933 c55f02353ac581e62caacf1924adab309697f3f2c689c98c4f7e8b1ba66ee6b1 &&
    sealed "$R" 602544 998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5 &&
    [ -x "$R" ] &&
    sealed "$I" 9015808 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 &&
    sealed "$K" 15128968 fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be &&
    [ "$(sha "$L")" = de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b ] &&
    [ -x "$L" ] &&
    [ "$(sha "$G/SHA256SUMS")" = 016f220abd48b3f026d11079b8fe3791c7ed098532052d7ace81523dc487e0e1 ] &&
    (cd "$G" && "$B" sha256sum -c SHA256SUMS) &&
    [ "$(sha "$LEGACY")" = 177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539 ] &&
    "$B" sha256sum -c "$LEGACY" &&
    sealed "$BASE" 682305938 91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f &&
    [ "$("$B" stat -c %a "$BASE")" = 444 ] || return 1
    for pair in libatomic.so.1:libatomic.so.1.2.0 libglib-2.0.so.0:libglib-2.0.so.0.8400.4 libpcre2-8.so.0:libpcre2-8.so.0.14.0 libslirp.so.0:libslirp.so.0.4.0; do
        link=${pair%%:*}; target=${pair#*:}
        [ -L "$G/lib/$link" ] && [ "$("$B" readlink "$G/lib/$link")" = "$target" ] &&
        [ "$("$B" readlink -f "$G/lib/$link")" = "$G/lib/$target" ] || return 1
    done
}
capacity() {
    # 1536 guest + 8 disk backend + max(280 startup,24 runtime+256 GPU)
    # +128 host +8 capture +8 evidence, preserving all free CMA; no COW.
    "$B" awk '
    $1=="MemFree:"||$1=="CmaFree:"||$1=="SwapTotal:" {
        if(NF!=3||$2!~/^[0-9]+$/||$3!="kB"||seen[$1]++)bad=1
        v[$1]=$2
    }
    END{
        if(bad||seen["MemFree:"]!=1||seen["CmaFree:"]!=1||seen["SwapTotal:"]!=1||v["SwapTotal:"]!=0||v["CmaFree:"]>v["MemFree:"])exit 2
        free=v["MemFree:"]-v["CmaFree:"]; required=1968*1024
        printf "general_free_KiB=%d required_KiB=%d margin_KiB=%d\n",free,required,free-required
        exit(free<required?3:0)
    }' "$1"
}
snapshot() {
    "$B" cat /proc/meminfo > "$1.meminfo" &&
    "$B" cat /proc/mounts > "$1.mounts" &&
    "$B" cat /proc/uptime > "$1.uptime" &&
    "$B" date -u +%FT%TZ > "$1.utc"
}
starttime() { "$B" sed 's/.*) //' "$1" | "$B" awk 'NF>=20{print $20;n++}END{exit(n!=1)}'; }
observe() {
    exec 8>&-
    printf 'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB\n'
    c=0
    while [ "$c" -lt 482 ] && [ ! -e "$S/raw-status" ]; do
        [ "$(starttime "/proc/$runner/stat" 2>/dev/null)" = "$ticks" ] || break
        t=$("$B" cut -d ' ' -f1 /proc/uptime)
        "$B" awk -v t="$t" -v p="$runner" -v st="$ticks" '
          $1=="MemFree:"{f=$2}$1=="CmaFree:"{c=$2}$1=="VmRSS:"{r=$2}$1=="VmHWM:"{h=$2}
          END{printf "%s %s %s %s %s %s %s\n",t,p,st,f,c,r,h}' /proc/meminfo "/proc/$runner/status" || break
        c=$((c+1))
        "$B" sleep 30
    done
}
runner() {
    set -- "$L" --inhibit-cache --library-path "$G/lib:$V/lib:$E/lib" "$R" "$K" "$I" 1536 8000000000 native \
        --extended-boot-budget --max-calls=1100000 --progress=4000000 \
        --profile16 --serial-stdin --rtc-host --native-kernel-zstd --rng-seed-host --runtime-stats --code-fingerprint \
        --disk-zstd="$BASE" --gpu-virgl=gl --gpu-output=720x1280:90 \
        --cmdline='console=tty0 console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable fbcon=nodefer'
    printf '%s\n' "$@" > "$S/argv.txt" && printf '%s\000' "$@" > "$S/argv.nul" || die argv
    unset LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_LOADER_DRIVER_OVERRIDE LIBGL_DRIVERS_PATH
    export EXO_NATIVE_CAPTURE_DIR="$S/capture-01"
    export __EGL_VENDOR_LIBRARY_FILENAMES="$E/nvidia.json"
    printf 'EXO_NATIVE_CAPTURE_DIR=%s\n__EGL_VENDOR_LIBRARY_FILENAMES=%s\n' "$EXO_NATIVE_CAPTURE_DIR" "$__EGL_VENDOR_LIBRARY_FILENAMES" > "$S/environment.txt" || die environment
    printf 'wall_seconds=%s\nram_mib=1536\nretired_limit=8000000000\nmax_calls=1100000\nroot_backend=compressed_readonly\nnew_cow_bytes=0\n' "$WALL" > "$S/limits.txt"
    ulimit -c 0 || die core
    "$B" mkfifo "$S/input" && exec 8<>"$S/input" || die input
    snapshot "$S/start" || die start
    "$B" timeout -s TERM -k 5 "$WALL" "$@" < "$S/input" 8>&- > "$S/serial.log" 2> "$S/runner.log" &
    runner=$!
    printf '%s\n' "$runner" > "$S/runner-pid"
    "$B" cat "/proc/$runner/stat" > "$S/runner-start.stat" || die runner_stat
    ticks=$(starttime "$S/runner-start.stat") || die runner_start
    observe > "$S/memory-samples.tsv" 2> "$S/memory-observer.stderr" &
    monitor=$!
    printf '%s\n' "$monitor" > "$S/memory-observer.pid"
    "$B" sleep 1
    "$B" cat "/proc/$runner/cmdline" > "$S/runner.cmdline" 2>/dev/null || :
    "$B" cat "/proc/$runner/status" > "$S/runner.status" 2>/dev/null || :
    wait "$runner"; rc=$?
    snapshot "$S/end" || die end
    printf '%s\n' "$rc" > "$S/raw-status.tmp" && "$B" mv "$S/raw-status.tmp" "$S/raw-status" || die status
    exec 8>&-
    "$B" sha256sum "$R" "$L" "$K" "$I" "$BASE" > "$S/final-inputs.sha256" || die final_hash
    "$B" grep -E '^(native-presenter |virtio-gpu |gpu-virgl |runtime-stats |progress |stop=|guest-code-fingerprint )' "$S/runner.log" > "$S/frame-counters.log" || :
    printf '{"schema":"p1-g03-completion-v1","runner_raw_status":%s,"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n' "$rc" > "$S/completion.json"
    wait "$monitor" || :
    printf 'G03_COMPLETE raw_status=%s\n' "$rc"
    return "$rc"
}
[ "$#" = 1 ] || die arguments
case "$1" in
preflight)
    [ ! -e "$S" ] && identity && inputs || die preflight
    capacity /proc/meminfo || die memory
    echo G03_PREFLIGHT_PASS
    ;;
launch)
    [ ! -e "$S" ] && identity && inputs || die launch_inputs
    capacity /proc/meminfo || die memory
    "$B" mkdir -m 700 "$S" || die attempt_exists
    "$B" cp "$0" "$S/launcher.sh" && "$B" chmod 700 "$S/launcher.sh" || die launcher
    sha "$S/launcher.sh" > "$S/launcher.sha256"
    printf '%s\n' "$BOOT" > "$S/host-boot-id"
    printf 'source=eb8e343d44fd297e2dee77eefabb5450288d1913\ntree=c55520da489697983255c5db4d6cdce1b2e32bf4\nbuilder=c7ca0feda86b6cb86e9f4724618ed055da66d092\nrunner_sha256=998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5\nshared_libraries=native09_identical_native10_native11_sha256sums\n' > "$S/build-contract"
    snapshot "$S/admission" && capacity "$S/admission.meminfo" > "$S/admission.memory" || die admission
    (trap '' HUP; exec 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; exec "$B" setsid "$B" sh "$S/launcher.sh" _supervise) < /dev/null > "$S/supervisor.stdout" 2> "$S/supervisor.stderr" &
    printf '%s\n' "$!" > "$S/launcher-pid"
    printf 'G03_DETACHED launcher_pid=%s\n' "$!"
    ;;
_supervise)
    trap '' HUP
    private_dir "$S" && [ "$0" = "$S/launcher.sh" ] && [ "$(sha "$0")" = "$(val "$S/launcher.sha256")" ] && identity || die supervisor_identity
    "$B" mkdir "$S/supervisor-once" || die repeated_supervisor
    printf '%s\n' "$$" > "$S/supervisor-pid"
    "$B" cat "/proc/$$/stat" > "$S/supervisor.stat"
    [ "$("$B" readlink "/proc/$$/fd/0")" = /dev/null ] || die supervisor_stdin
    inputs || die supervisor_inputs
    snapshot "$S/final-admission" && capacity "$S/final-admission.meminfo" > "$S/final-admission.memory" || die final_memory
    "$B" mkdir -m 700 "$S/capture-01" || die capture
    runner
    exit "$?"
    ;;
*) die mode;;
esac
