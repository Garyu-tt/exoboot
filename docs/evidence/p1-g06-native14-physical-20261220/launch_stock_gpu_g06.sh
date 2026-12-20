#!/p0/busybox sh
# G06: original kernel and driver fixture; read-only stock Ubuntu disk;
# native14 binary + byte-identical verified native09 shared libraries.
# No COW, guest network, input forwarding, firmware or SD writes.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g06-01
S=$D/sample-g06
PRE=/run/p0/p1-stock-gpu-g04-01/sample-g04
F=/run/p0/p1-stock-gpu-g05-01/sample-g05
U=/run/p0/p1-native13-physical-01
N=/run/p0/p1-native14-physical-01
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
WALL=24000
die() { printf 'G06_REFUSED %s\n' "$1" >&2; exit 2; }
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
ram_dir() {
    # Linux tmpfs and ramfs, including the initramfs root.
    case "$("$B" stat -f -c %t "$1")" in
        1021994|01021994|858458f6|ffffffff858458f6) return 0 ;;
        *) return 1 ;;
    esac
}
previous() {
    private_dir "$PRE" &&
    ram_dir "$PRE" &&
    [ "$(val "$PRE/host-boot-id")" = "$BOOT" ] &&
    [ "$(val "$PRE/start.utc")" = 2026-12-20T01:08:26Z ] &&
    [ "$(val "$PRE/end.utc")" = 2026-12-20T03:45:22Z ] &&
    [ "$(val "$PRE/raw-status")" = 3 ] &&
    [ "$(val "$PRE/runner-pid")" = 6359 ] &&
    [ "$(val "$PRE/supervisor-pid")" = 5753 ] &&
    [ "$(val "$PRE/launcher-pid")" = 5753 ] &&
    [ "$(val "$PRE/memory-observer.pid")" = 6366 ] &&
    sealed "$PRE/runner-start.stat" 251 bfd3096129edb6dcfd02145fd507a4b87d7373add3df0f9cb403ae4daba3529e &&
    [ "$("$B" awk '{print $1}' "$PRE/runner-start.stat")" = 6359 ] &&
    [ "$(starttime "$PRE/runner-start.stat")" = 18172235 ] &&
    [ ! -e /proc/6359 ] && [ ! -e /proc/5753 ] && [ ! -e /proc/6366 ] &&
    [ ! -e "$PRE/raw-status.tmp" ] && [ ! -L "$PRE/raw-status.tmp" ] &&
    sealed "$PRE/launcher.sh" 12224 ac424a745d3c9350aa7cdfc0ecddc7bfdcb963176ecb781e15d3e113a7752ba2 &&
    sealed "$PRE/argv.nul" 769 a5f7e9604edf7da0337f592525be16b18132fe9eadecd13bb1beb95331a4241e &&
    sealed "$PRE/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$PRE/end.utc" 21 5856bb3aa620eec3424163bc44ca112d0e5c71436190a35d5eda3661dfa72068 &&
    sealed "$PRE/completion.json" 119 77357bd46b2cc74e471c843ab8ba963b1266eb1e7835c3e3a2d1b3bf01c29842 &&
    sealed "$PRE/serial.log" 71869 05a2f3cefc594d7891c8403c725e53bda207b5daf2406469ed7347034a31728c &&
    sealed "$PRE/runner.log" 4299540 0f979b36d8c38aeac9a20c76cff81c84022e64b8ef06cc1f9a81f901cb65dba7 &&
    sealed "$PRE/memory-samples.tsv" 16703 d850797b43c82181067dd5628e0915295d8a3a020943f3e08cf922aebcc2d7a0
}
refused_g05() {
    private_dir "$F" && ram_dir "$F" && private_dir "$F/supervisor-once" &&
    [ ! -e /proc/17631 ] &&
    sealed "$F/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$F/launcher.sha256" 65 d23fbaf69a8ecddba634065687fef767df1a18baad8997cb95b7ea2fdb69109a &&
    sealed "$F/supervisor-pid" 6 f703921f41e7ae7e20d64fbe8d10688bc62aad4154b4de79150439dae206a5f5 &&
    sealed "$F/launcher-pid" 6 f703921f41e7ae7e20d64fbe8d10688bc62aad4154b4de79150439dae206a5f5 &&
    sealed "$F/launcher.sh" 12872 3237f285b88fe07b9211da9fad7ec4ec286036b30a67db133886d87f54eaad9a &&
    sealed "$F/supervisor.stat" 263 478b82dc4b727fe7f6d3b56fe8966444a3244df58f53e27a670424b69c6400b1 &&
    sealed "$F/supervisor.stderr" 25 dbc5c2756ddd82e347944693b6cbdb8ca8bc82bc20471136aef5ccffd9427cab &&
    sealed "$F/admission.memory" 60 ef3248863b4b01a95aa44057294a847f70a509049af409bb0e39989a99cb03c3 &&
    sealed "$F/final-admission.memory" 62 d731c0f4c4643b98346a73d63cef471b00562c3f0a4d72a63b0d18c784b23aa8 &&
    sealed "$F/final-admission.meminfo" 1417 68b02c40dda7ab3c103f593b8d4000d13345e86ae31629f52a4ef5327a69ed2c &&
    sealed "$F/build-contract" 386 d8543c37c72d2506faa4e9d401bcf377f0735955706540e4167d2ca7373f064d &&
    [ "$(val "$F/supervisor.stderr")" = "G05_REFUSED final_memory" ] || return 1
    for entry in capture-01 argv.nul argv.txt environment.txt limits.txt input start.meminfo start.mounts start.uptime start.utc serial.log runner.log runner-pid runner-start.stat runner.cmdline runner.status memory-observer.pid memory-observer.stderr memory-samples.tsv end.meminfo end.mounts end.uptime end.utc raw-status.tmp raw-status final-inputs.sha256 frame-counters.log completion.json; do
        [ ! -e "$F/$entry" ] && [ ! -L "$F/$entry" ] || return 1
    done
}
identity() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
    [ "$(val /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    private_dir "$D" && ram_dir "$D" && previous && refused_g05 &&
    private_dir "$N" && ram_dir "$N" &&
    private_dir "$U" && ram_dir "$U" &&
    private_dir "$U/movd-01" &&
    sealed "$U/x64-sse-scalar-moves" 1129776 e917b07c0fec0ac5b574d29f54754b2a76676b3bc33ab237623d14219e399af5 && [ -x "$U/x64-sse-scalar-moves" ] &&
    sealed "$U/movd-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$U/movd-01/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$U/movd-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$U/tls-call-01" &&
    sealed "$U/x64-system-stack" 1062488 8ef62e6be2325554ad2f6136f177a4c3a35cb082a603324f33baf52845a942c5 && [ -x "$U/x64-system-stack" ] &&
    sealed "$U/tls-call-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$U/tls-call-01/run.stdout" 171 5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b &&
    sealed "$U/tls-call-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$U/half-store-01" &&
    sealed "$U/x64-sse-half-store" 1129456 dcbdd6990e3381bd2e168209ecbda9804b652effad22612308cc28237ba0070b && [ -x "$U/x64-sse-half-store" ] &&
    sealed "$U/half-store-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$U/half-store-01/run.stdout" 91 98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0 &&
    sealed "$U/half-store-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    no_guest
}
inputs() {
    sealed "$R" 668464 ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5 &&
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
    # 1280 guest + 8 disk backend + max(280 startup,24 runtime+256 GPU)
    # +128 host +8 capture +16 evidence +16 extra, preserving all free CMA; no COW.
    "$B" awk '
    $1=="MemFree:"||$1=="CmaFree:"||$1=="SwapTotal:" {
        if(NF!=3||$2!~/^[0-9]+$/||$3!="kB"||seen[$1]++)bad=1
        v[$1]=$2
    }
    END{
        if(bad||seen["MemFree:"]!=1||seen["CmaFree:"]!=1||seen["SwapTotal:"]!=1||v["SwapTotal:"]!=0||v["CmaFree:"]>v["MemFree:"])exit 2
        free=v["MemFree:"]-v["CmaFree:"]; required=1736*1024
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
    while [ "$c" -lt 802 ] && [ ! -e "$S/raw-status" ]; do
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
    set -- "$L" --inhibit-cache --library-path "$G/lib:$V/lib:$E/lib" "$R" "$K" "$I" 1280 12000000000 native \
        --graphics-boot-budget --max-calls=1650000 --progress=8000000 \
        --installed1280 --serial-stdin --rtc-host --native-kernel-zstd --rng-seed-host --runtime-stats --code-fingerprint \
        --disk-zstd="$BASE" --gpu-virgl=gl --gpu-output=720x1280:90 \
        --cmdline='console=tty0 console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable fbcon=nodefer'
    printf '%s\n' "$@" > "$S/argv.txt" && printf '%s\000' "$@" > "$S/argv.nul" || die argv
    sealed "$S/argv.nul" 773 186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3 || die argv_seal
    unset LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_LOADER_DRIVER_OVERRIDE LIBGL_DRIVERS_PATH
    export EXO_NATIVE_CAPTURE_DIR="$S/capture-01"
    export __EGL_VENDOR_LIBRARY_FILENAMES="$E/nvidia.json"
    printf 'EXO_NATIVE_CAPTURE_DIR=%s\n__EGL_VENDOR_LIBRARY_FILENAMES=%s\n' "$EXO_NATIVE_CAPTURE_DIR" "$__EGL_VENDOR_LIBRARY_FILENAMES" > "$S/environment.txt" || die environment
    printf 'wall_seconds=%s\nram_mib=1280\nhosted_layout=installed1280\nretired_limit=12000000000\nmax_calls=1650000\nprogress=8000000\nroot_backend=compressed_readonly\nnew_cow_bytes=0\n' "$WALL" > "$S/limits.txt" || die limits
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
    printf '{"schema":"p1-g06-completion-v1","runner_raw_status":%s,"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n' "$rc" > "$S/completion.json"
    wait "$monitor" || :
    printf 'G06_COMPLETE raw_status=%s\n' "$rc"
    return "$rc"
}
[ "$#" = 1 ] || die arguments
case "$1" in
preflight)
    [ ! -e "$S" ] && [ ! -L "$S" ] && identity && inputs || die preflight
    capacity /proc/meminfo || die memory
    echo G06_PREFLIGHT_PASS
    ;;
launch)
    [ ! -e "$S" ] && [ ! -L "$S" ] && identity && inputs || die launch_inputs
    capacity /proc/meminfo || die memory
    "$B" mkdir -m 700 "$S" || die attempt_exists
    "$B" cp "$0" "$S/launcher.sh" && "$B" chmod 700 "$S/launcher.sh" || die launcher
    sha "$S/launcher.sh" > "$S/launcher.sha256"
    printf '%s\n' "$BOOT" > "$S/host-boot-id"
    printf 'source=5cb0883777e67d136f34a49ddf9641c0df5a9669\ntree=252002d29409124d0b0aab2756d820aa04ed52c7\nbuilder=b594cfb14e521227debcc96c226199a3a5ab37c4\nrunner_sha256=ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5\ncontract_sha256=d55866b1ed4d97940f6b0170ce2ec9b527112e39c4c484b98f71864c72da9923\nshared_libraries=native09_identical_native10_native11_native12_native13_native14_sha256sums\ncontrol_x64-sse-scalar-moves=native13\ncontrol_x64-system-stack=native13\ncontrol_x64-sse-half-store=native13\n' > "$S/build-contract" || die contract
    snapshot "$S/admission" && capacity "$S/admission.meminfo" > "$S/admission.memory" || die admission
    (trap '' HUP; exec 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; exec "$B" setsid "$B" sh "$S/launcher.sh" _supervise) < /dev/null > "$S/supervisor.stdout" 2> "$S/supervisor.stderr" &
    printf '%s\n' "$!" > "$S/launcher-pid"
    printf 'G06_DETACHED launcher_pid=%s\n' "$!"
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
