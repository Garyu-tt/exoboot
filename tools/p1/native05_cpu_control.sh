#!/p0/busybox sh
# Root-owned, separately invoked modes. Never stops a guest or changes USB.
# offload removes only exact backed native03 copies; run requires closed S33.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-native05-cpu-control-02
OLD=/run/p0/p1-stock-amd64v1-s32-01/runtime
ARCHIVE=/run/p0/p1-stock-amd64v1-s32-01/runtime-addon.tar.gz
S33=/run/p0/p1-stock-amd64v1-s33-01/sample-33
S33_BINARY=/run/p0/p1-stock-amd64v1-s33-01/runtime/bin/linux_direct16
S33_SHA=81d08ef45a43aba9d2c20e71626cb4060091c4a6a5186d9759ac7615e1a3a25d
PID=20200
START=8209942
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
CPU=$D/x64-sse-approx
CPU_SHA=ea5758523a8c942fd31b82abb18785b2baa715347fc1cfb1ceee85f81b16a9bc
ARCHIVE_SHA=6b7e741a63a2bfa91b647a97516f668cbd575e9bc411f9dc28f468ca4714620e
MARKER='Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS'

die() { printf 'NATIVE05_CONTROL_REFUSED %s\n' "$1" >&2; exit "${2:-2}"; }
decimal() { case "$1" in ''|*[!0-9]*) return 1;; esac; }
value() { [ -f "$1" ] && [ ! -L "$1" ] && "$B" cat "$1"; }
canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }
owned() { owned_mode=$("$B" stat -c %a "$1") && [ "$("$B" stat -c %u "$1")" = 0 ] && [ "$((0$owned_mode & 0022))" -eq 0 ]; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {print $1; n++} END {exit(n!=1)}'; }
private_dir() { [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
regular() { [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" && owned "$1" && [ "$("$B" stat -c %h "$1")" = 1 ]; }
seal() { regular "$1" && [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]; }
identity() { "$B" stat -c '%d:%i:%s:%b:%Y:%Z:%h' "$1"; }
starttime() { "$B" sed 's/.*) //' "$1" | "$B" awk 'NF>=20 {print $20; n++} END {exit(n!=1)}'; }
host_identity() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
        [ "$(value /proc/sys/kernel/random/boot_id)" = "$BOOT" ] && private_dir "$D" || return 1
    case "$("$B" stat -f -c %t "$D")" in 858458f6|1021994) ;; *) return 1;; esac
    "$B" od -An -w16 -tu8 /proc/self/auxv | "$B" awk '$1==6 {if($2==4096) good++; else bad=1} END {exit(good!=1 || bad)}'
}
s33_state() {
    private_dir "$S33" && [ "$(value "$S33/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S33/runner-pid")" = "$PID" ] && regular "$S33/runner-start.stat" &&
        [ "$(starttime "$S33/runner-start.stat")" = "$START" ] &&
        [ "$("$B" awk '{print $1}' "$S33/runner-start.stat")" = "$PID" ] &&
        regular "$S33_BINARY" && [ "$(sha "$S33_BINARY")" = "$S33_SHA" ] || return 1
    if [ -e "/proc/$PID" ]; then
        [ "$(starttime "/proc/$PID/stat")" = "$START" ] || return 1
        "$B" tr '\000' '\n' < "/proc/$PID/cmdline" | "$B" grep -Fx "$S33_BINARY" > /dev/null || return 1
        inode=$("$B" stat -c %i "$S33_BINARY") || return 1
        "$B" awk -v inode="$inode" -v path="$S33_BINARY" '$5==inode && $6==path && $2~/x/ {found=1} END {exit(!found)}' "/proc/$PID/maps" || return 1
        printf 'active\n'
    else
        raw=$(value "$S33/raw-status") && decimal "$raw" && [ "$raw" -le 255 ] || return 1
        end=$(value "$S33/end.utc") || return 1
        printf '%s\n' "$end" | "$B" grep -Ex '[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z' >/dev/null || return 1
        printf 'closed status=%s end=%s\n' "$raw" "$end"
    fi
}
inventory() {
    "$B" cat <<'INVENTORY'
F|MANIFEST.json|150618|717f174e4f3e65ebba9bd5464e780e9a7132ed3967aba3bc9521585c254fd352
F|SHA256SUMS|2038|d4c1d05cb27b0c5706e7f07d0d54e00192ca6b5ed80e4841e556991e0c64b3e2
F|atomic-dependency.json|720|ec2e4b11cc14e518620d105189242b2f46f715bb7b2e7018b8eb1d8ba72580b5
F|bin/linux_direct16|600856|559fc83d9e4d0aeb64856e11311853e2cb752e97f4e71f282307b48d61f2b8a6
F|build_integrated_runtime.py|28996|5265b092f439898b22b36867894d9d4ad0715449955ac0bd42efdfc477d9f089
F|dependencies.json|10024|0bff294aec78a57e51efbf7267285dd9159ad14a9385a08c1725d9f8c271f89b
F|integrated.mk|794|4a66e91fa00b1d0011e8427c086a77d5a117b903f16656f1b5b23a5fdf6c9efd
L|lib/libatomic.so.1|libatomic.so.1.2.0|-
F|lib/libatomic.so.1.2.0|67800|6465c95aef505776652e9caf582d54c67b8e6314ae5a26973bd188b8f5d56c8e
L|lib/libglib-2.0.so.0|libglib-2.0.so.0.8400.4|-
F|lib/libglib-2.0.so.0.8400.4|1511048|a8458849feaa22469c20baf36917c3538bf75d52da710097b5829b6d4a95a6d1
L|lib/libpcre2-8.so.0|libpcre2-8.so.0.14.0|-
F|lib/libpcre2-8.so.0.14.0|657952|4b3eb9a1c37310c689a156a7c0431ec0148a375b9bbe40725a4af7378a6bc1d5
L|lib/libslirp.so.0|libslirp.so.0.4.0|-
F|lib/libslirp.so.0.4.0|141312|ffe556f1ce4bf3470de7650fa0028dca636cad14ef8643696c62a4fdfe08d0e0
F|licenses/libatomic1.copyright|69004|20390f8a6f3b1e4d7cb45dd8652dabb259bbef688cbad839bcdb0b9ba7252f79
F|licenses/libevdev.COPYING|1499|6f13de7ce28e4948ba95170e0723ee1254c1978ce1f127af82aeca597b567cb9
F|licenses/libglib2.0-0t64.copyright|55072|b9fe78c8a0720c051c9ac8e8c6f25663b54f228e501d24fc0ba89c66cec7f7c1
F|licenses/libpcre2-8-0.copyright|6627|e915cde4251f96ec6af107ecd2e194440a4e69440893b0c982802f8a1e4ae40a
F|licenses/libslirp0.copyright|4694|cf36041c93e4288fe77d84b4580040d21baef1deb5f065f4ce4c93601db9cb6d
F|licenses/zstd.COPYING|18091|f9c375a1be4a41f7b70301dd83c91cb89e41567478859b77eef375a52d782505
F|licenses/zstd.LICENSE|1549|7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8
F|native-source.tgz|9406|670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19
F|preflight-bzImage|4096|ce9149c00b179bbff813c0f33dbd2e255b4da5239ad41a64e3226130e16c4818
F|preflight-initrd|1|a83dd0ccbffe39d071cc317ddf6e97f5c6b1c87af91919271f9fa140b0508c6c
F|run-linux-direct16.sh|426|176a615f675a2ae4f1709b36272bd7e95b72625cb8ec01419c24d691c345c582
F|source.bundle|5335579|5a791f29f841d729dd1d8a50a5716de1b25b6a7198ea9307c3963213a8edbb7a
F|zstd-dependency.json|4750|4d51774d962119913a762c4e5452caff4f80fb1edaf308356b87ae5c9c0a0439
INVENTORY
}
verify_old() {
    seal "$ARCHIVE" 6553039 "$ARCHIVE_SHA" && [ "$("$B" stat -c %b "$ARCHIVE")" = 12800 ] || return 1
    for dir in "$OLD" "$OLD/bin" "$OLD/lib" "$OLD/licenses"; do
        [ -d "$dir" ] && [ ! -L "$dir" ] && canonical "$dir" && owned "$dir" || return 1
    done
    [ "$("$B" find "$OLD" -mindepth 1 | "$B" wc -l)" -eq 31 ] || return 1
    [ "$("$B" find "$OLD" -type f | "$B" wc -l)" -eq 24 ] || return 1
    [ "$("$B" find "$OLD" -type l | "$B" wc -l)" -eq 4 ] || return 1
    [ "$("$B" find "$OLD" -type d | "$B" wc -l)" -eq 4 ] || return 1
    inventory | while IFS='|' read -r kind name a b; do
        if [ "$kind" = F ]; then
            seal "$OLD/$name" "$a" "$b" || exit 1
        else
            [ -L "$OLD/$name" ] && [ "$("$B" readlink "$OLD/$name")" = "$a" ] &&
                [ "$("$B" readlink -f "$OLD/$name")" = "$OLD/lib/$a" ] || exit 1
        fi
    done
}
old_identities() {
    identity "$ARCHIVE" || return 1
    inventory | while IFS='|' read -r kind name a b; do
        [ "$kind" != F ] || identity "$OLD/$name" || exit 1
    done
}
old_reference_keys() {
    # Linux dev_t encoding matches /proc/maps major:minor. Inode checks also
    # catch a bind-mounted alias whose displayed path differs from OLD.
    device=$("$B" stat -c %d "$ARCHIVE") || return 1
    major=$(((device >> 8 & 4095) | (device >> 32 & ~4095)))
    minor=$(((device & 255) | (device >> 12 & ~255)))
    map_device=$(printf '%x:%x' "$major" "$minor")
    for file in "$ARCHIVE" "$OLD" "$OLD/bin" "$OLD/lib" "$OLD/licenses"; do
        [ "$("$B" stat -c %d "$file")" = "$device" ] || return 1
        "$B" stat -c '%d:%i' "$file" || return 1
    done
    inventory | while IFS='|' read -r kind name a b; do
        [ "$kind" = F ] || continue
        [ "$("$B" stat -c %d "$OLD/$name")" = "$device" ] || exit 1
        "$B" stat -c '%d:%i' "$OLD/$name" || exit 1
    done
}
old_unreferenced() {
    # Point-in-time checks under the root coordinator's exclusive path ownership.
    # Missing/inaccessible userspace proc entries refuse; exited processes may vanish.
    for process in /proc/[0-9]*; do
        [ -d "$process" ] || continue
        "$B" grep -F -e "$OLD" -e "$ARCHIVE" "$process/maps" > "$record/proc-match.tmp" 2> "$record/proc-read.stderr"
        found=$?
        [ "$found" -ne 0 ] || { printf '%s maps\n' "$process" >> "$record/blocked-reference"; return 1; }
        [ "$found" -eq 1 ] || { [ ! -d "$process" ] && continue; return 1; }
        "$B" awk -F: -v wanted="$map_device" '
            NR==FNR { inode[$2]=1; next }
            { n=split($0,f," "); split(f[4],d,":");
              sub(/^0+/,"",d[1]); sub(/^0+/,"",d[2]);
              dev=(d[1]==""?"0":d[1]) ":" (d[2]==""?"0":d[2]);
              if(dev==wanted && inode[f[5]]) found=1 }
            END {exit(found?0:1)}' "$record/reference-keys" "$process/maps" 2> "$record/proc-inode.stderr"
        found=$?
        [ ! -s "$record/proc-inode.stderr" ] || { [ ! -d "$process" ] && continue; return 1; }
        [ "$found" -ne 0 ] || { printf '%s mapped inode\n' "$process" >> "$record/blocked-reference"; return 1; }
        [ "$found" -eq 1 ] || { [ ! -d "$process" ] && continue; return 1; }
        for entry in "$process/cwd" "$process/exe" "$process/root" "$process"/fd/*; do
            [ -L "$entry" ] || continue
            target=$("$B" readlink "$entry" 2>/dev/null) || {
                [ ! -L "$entry" ] && continue
                # Kernel threads/zombies have no userspace maps/argv and may
                # expose unreadable cwd/exe links. Never excuse an unreadable fd.
                case "$entry" in */fd/*) return 1;; esac
                maps_head=$("$B" head -c 1 "$process/maps" 2>/dev/null) &&
                    argv_head=$("$B" head -c 1 "$process/cmdline" 2>/dev/null) &&
                    [ -z "$maps_head" ] && [ -z "$argv_head" ] && continue
                return 1
            }
            case "$target" in "$OLD"*|"$ARCHIVE"*) printf '%s %s\n' "$entry" "$target" >> "$record/blocked-reference"; return 1;; esac
            key=$("$B" stat -L -c '%d:%i' "$entry" 2>/dev/null) || { [ ! -L "$entry" ] && continue; return 1; }
            "$B" grep -Fx "$key" "$record/reference-keys" >/dev/null
            found=$?
            [ "$found" -ne 0 ] || { printf '%s open inode\n' "$entry" >> "$record/blocked-reference"; return 1; }
            [ "$found" -eq 1 ] || return 1
        done
    done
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
mode=$1
case "$mode" in
plan)
    printf 'native05 CPU plan: offload only %s and %s\n' "$OLD" "$ARCHIVE"
    printf 'run requires closed S33, no guest process, host128MiB + control40MiB above CMA; no live-anon credit\n'
    printf 'CPU=%s sha256=%s AS=32MiB stack=1MiB cpu=30s wall=60s grace=2s nice=19 method=verified-self-renice\n' "$CPU" "$CPU_SHA"
    exit 0;;
offload|run) ;; *) die mode;;
esac
host_identity || die host_identity
state_before=$(s33_state) || die s33_identity
case "$mode" in
offload)
    record=$D/offload-attempt-$$
    "$B" mkdir "$record" || die record_reuse
    printf '%s\n' "$state_before" > "$record/s33.before"
    verify_old || die old_payload_seal
    inventory > "$record/inventory.tsv"
    old_identities > "$record/identities.before" || die old_identity
    old_reference_keys > "$record/reference-keys" || die old_reference_keys
    "$B" du -sk "$OLD" > "$record/runtime-du.before" || die old_blocks
    snapshot before || die snapshot
    old_unreferenced || die old_process_reference
    old_identities > "$record/identities.final" || die old_identity
    "$B" cmp -s "$record/identities.before" "$record/identities.final" || die old_changed
    verify_old || die old_payload_changed
    [ "$(s33_state)" = "$state_before" ] && host_identity || die changed_host
    "$B" mkdir "$D/offload-once" || die offload_reuse
    # No recursive removal and no wildcard. Every target came from the sealed
    # inventory; the S32 initrd, sample, COW and all other siblings are excluded.
    inventory | while IFS='|' read -r kind name a b; do
        "$B" rm -- "$OLD/$name" || exit 1
        printf '%s\n' "$name"
    done > "$record/removed-members" || die partial_offload
    "$B" rmdir "$OLD/bin" "$OLD/lib" "$OLD/licenses" "$OLD" || die partial_offload
    "$B" rm -- "$ARCHIVE" || die partial_offload
    [ ! -e "$OLD" ] && [ ! -L "$OLD" ] && [ ! -e "$ARCHIVE" ] && [ ! -L "$ARCHIVE" ] || die offload_not_absent
    printf 'runtime_present=0 archive_present=0 remaining_named_blocks=0 memory_credit_bytes=0\n' > "$record/objects.after"
    snapshot after || die snapshot
    host_identity || die host_identity_after
    state_after=$(s33_state) || die s33_identity_after
    printf '%s\n' "$state_after" > "$record/s33.after"
    [ "$state_after" = "$state_before" ] || die s33_state_changed_after_offload
    printf 'NATIVE03_OFFLOAD_COMPLETE record=%s no_memory_credit_assumed=true\n' "$record"
    ;;
run)
    case "$state_before" in closed\ *) ;; *) die s33_still_active;; esac
    no_guest_process || die guest_not_quiescent
    seal "$CPU" 1130608 "$CPU_SHA" && [ -x "$CPU" ] || die cpu_seal
    record=$D/run-attempt-$$
    "$B" mkdir "$record" || die record_reuse
    printf '%s\n' "$state_before" > "$record/s33.before"
    snapshot before || die snapshot
    control_capacity "$record/before.meminfo" > "$record/admission.json" || die memory_admission 3
    [ "$(s33_state)" = "$state_before" ] && no_guest_process && host_identity || die changed_host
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
    state_after=$(s33_state) || die s33_identity_after
    printf '%s\n' "$state_after" > "$record/s33.after"
    [ "$state_after" = "$state_before" ] && no_guest_process && host_identity || die changed_host_after
    seal "$CPU" 1130608 "$CPU_SHA" || die cpu_changed_after
    [ "$status" -eq 0 ] && [ ! -s "$record/stderr" ] &&
        [ "$("$B" grep -Fxc "$MARKER" "$record/stdout")" = 1 ] || die cpu_control_failed 3
    printf 'NATIVE05_CPU_CONTROL_PASS record=%s kde_claimed=false\n' "$record"
    ;;
esac
