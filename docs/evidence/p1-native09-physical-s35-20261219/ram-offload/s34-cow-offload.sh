#!/p0/busybox sh
# Prepared locally only. Root coordinator owns all deployment and invocation.
# Only mutation mode: ordinary umount of this exact, closed, backed-up COW.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-amd64v1-s34-01
S=$D/sample-34
E=$D/export-final-01
M=$D/cow/tmpfs
C=$M/root.cow
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
BACKUP_RECEIPT_SHA=d35a5d09299333bb95cb399e023849becae80569956b76894251c400c2b74c2d
ARCHIVE_SHA=d8cec24cebd0c9ac2fa114cc35d7856cd183700eae03d8d07a4f966378285ba8
COW_SHA=4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7
fail() { printf 'S34_COW_OFFLOAD_REFUSED %s\n' "$1" >&2; exit 2; }
decimal() { case "$1" in ''|*[!0-9]*) return 1;; esac; }
canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }
regular() { [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%h' "$1")" = 0:1 ]; }
value() { regular "$1" && "$B" cat "$1"; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {v=$1;n++} END {if(n!=1) exit 2;print v}'; }
seal() { regular "$1" && [ "$("$B" stat -c %s "$1")" = "$2" ] && [ "$(sha "$1")" = "$3" ]; }
private_dir() { [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
closed_s34() {
    [ "$(value "$S/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S/start.utc")" = 2026-12-18T23:36:13Z ] &&
        [ "$(value "$S/raw-status")" = 3 ] &&
        [ "$(value "$S/end.utc")" = 2026-12-19T02:08:47Z ] &&
        [ "$(value "$S/runner-pid")" = 31202 ] &&
        regular "$S/runner-start.stat" &&
        [ "$("$B" awk '{print $1}' "$S/runner-start.stat")" = 31202 ] &&
        [ "$("$B" sed 's/.*) //' "$S/runner-start.stat" | "$B" awk '{print $20}')" = 8978916 ] || return 1
    seal "$S/completion.json" 187 4f91c8dba80e4575c244aaad3db1bb796040651cbd6c441aa1862a99662ff6f2 &&
        "$B" grep -Fx 'S34_COMPLETE raw_status=3' "$S/supervisor.stdout" >/dev/null || return 1
    for name in runner-pid supervisor-pid memory-observer.pid launcher-pid; do
        pid=$(value "$S/$name") || return 1
        decimal "$pid" && [ "${#pid}" -le 10 ] && [ "$pid" -gt 1 ] && [ ! -e "/proc/$pid" ] || return 1
    done
}
no_guest_process() {
    for cmd in /proc/[0-9]*/cmdline; do
        process=${cmd%/cmdline}; [ -d "$process" ] || continue
        argv=$("$B" tr '\000' '\n' < "$cmd" 2>/dev/null) || { [ ! -d "$process" ] && continue; return 1; }
        printf '%s\n' "$argv" | "$B" grep -Eq '(^|/)(linux_direct16|ld16-fixed-replay[^/]*|ld16-reference[^/]*|linux-replay)$'
        [ "$?" -eq 1 ] || return 1
    done
}
mount_identity() {
    private_dir "$M" && [ "$(value "$S/cow-mount.inode")" = 21:79779 ] &&
        [ "$("$B" stat -c '%d:%i' "$M")" = 21:79779 ] &&
        [ "$("$B" stat -f -c '%t:%s:%b' "$M")" = 1021994:4096:32768 ] || return 1
    "$B" awk -v m="$M" '
        $2==m {n++;if($0!="p1-s34-cow " m " tmpfs rw,nosuid,nodev,noexec,relatime,size=131072k,mode=700 0 0") bad=1}
        index($2,m "/")==1 {bad=1}
        END {exit(n!=1 || bad)}' /proc/mounts || return 1
    # Refuse bind aliases or child mounts in this namespace, including aliases
    # not displaying the original pathname. dev_t 21 is major 0, minor 21.
    "$B" awk -v m="$M" '$3=="0:21" {n++;if($4!="/" || $5!=m) bad=1} index($5,m "/")==1 {bad=1} END {exit(n!=1 || bad)}' /proc/self/mountinfo || return 1
    [ "$("$B" find "$M" -mindepth 1 | "$B" wc -l)" -eq 1 ] &&
        regular "$C" && [ "$("$B" stat -c '%d:%i:%s:%Y:%Z:%h' "$C")" = 21:79802:134164480:1797636975:1797636975:1 ]
}
inventory_seals() {
    seal "$E/files.txt" 1632 e7b667e11e2e2a0a0ccde4577a711cff194c497d4e11ab597f5e9137b6f5b380 &&
        seal "$E/source.sha256" 5394 87f616b3d2189ebd8e103fe1d1d1b5a1ce48c64d876d0689fbc66fd90110d6ec &&
        seal "$E/source.sizes" 1848 eaadc2686336d75bfa9e45dc3afde6850f084574485c3a359e2144619c3cb36b &&
        seal "$E/source.identity" 3673 c9e430adecc1ee818f3cde4fb689b4d0824a8677e8cb1cbc40cb06834c801114 &&
        seal "$E/source.allocation" 1762 1c23f029647bdfe3086a52b1c4066db8a956c93ea186bf27cdd555fcb69daa86
}
source_identities() {
    while read -r name wanted; do
        [ "$name" != cow/tmpfs/root.cow ] || [ "$1" != sample_only ] || continue
        regular "$D/$name" && [ "$("$B" stat -c '%d:%i:%s:%Y:%Z:%h' "$D/$name")" = "$wanted" ] || return 1
    done < "$E/source.identity"
}
source_hashes() {
    while read -r wanted name; do
        [ "$name" != cow/tmpfs/root.cow ] || [ "$1" != sample_only ] || continue
        regular "$D/$name" && [ "$(sha "$D/$name")" = "$wanted" ] || return 1
    done < "$E/source.sha256"
}
no_cow_references() {
    # Point-in-time guard under coordinator-exclusive ownership. Normal umount
    # supplies the final kernel busy check. No forced or lazy unmount exists.
    for process in /proc/[0-9]*; do
        [ -d "$process" ] || continue
        "$B" awk -v m="$M" '
          { split($4,d,":");sub(/^0+/,"",d[1]);sub(/^0+/,"",d[2]);
            major=(d[1]==""?"0":d[1]);minor=(d[2]==""?"0":d[2]);
            if((major=="0" && minor=="15" && $5==79802) || index($0,m)) found=1 }
          END {exit(found?3:0)}' "$process/maps" 2>/dev/null
        rc=$?
        [ "$rc" -eq 0 ] || { [ ! -d "$process" ] && continue; printf 'blocked_maps=%s\n' "$process";return 1; }
        for entry in "$process/cwd" "$process/exe" "$process/root" "$process"/fd/*; do
            [ -L "$entry" ] || continue
            target=$("$B" readlink "$entry" 2>/dev/null) || {
                [ ! -L "$entry" ] && continue
                case "$entry" in */fd/*) return 1;; esac
                maps_head=$("$B" head -c 1 "$process/maps" 2>/dev/null) &&
                    argv_head=$("$B" head -c 1 "$process/cmdline" 2>/dev/null) &&
                    [ -z "$maps_head" ] && [ -z "$argv_head" ] && continue
                return 1
            }
            case "$target" in "$M"|"$M"/*) printf 'blocked_reference=%s target=%s\n' "$entry" "$target";return 1;; esac
            key=$("$B" stat -L -c '%d:%i' "$entry" 2>/dev/null) || { [ ! -L "$entry" ] && continue;return 1; }
            case "$key" in 21:*) printf 'blocked_device_reference=%s identity=%s\n' "$entry" "$key";return 1;; esac
        done
    done
}
memory_gate() {
    # Preserve the existing archive/readback envelope. No reclaim credit.
    "$B" awk '$1=="MemFree:" || $1=="CmaFree:" || $1=="SwapTotal:" {
      if(NF!=3 || $2!~/^[0-9]+$/ || length($2)>10 || $3!="kB" || seen[$1]++) bad=1;value[$1]=$2}
      END {if(bad || seen["MemFree:"]!=1 || seen["CmaFree:"]!=1 || seen["SwapTotal:"]!=1 || value["SwapTotal:"]!=0 || value["MemFree:"]<value["CmaFree:"]) exit 2;
      unreserved=(value["MemFree:"]-value["CmaFree:"])*1024;printf "unreserved_bytes=%.0f\n",unreserved;exit(unreserved<432*1048576?3:0)}' /proc/meminfo
}
protected_identity() {
    for p in "$D/runtime/bin/linux_direct16" /run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1 /run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic /run/p0/p1-stock-amd64v1-s32-01/initrd.img /run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz; do
        # S32 initrd.img intentionally hardlinks the retained expanded CPIO.
        # This read-only identity guard preserves its exact link count; COW
        # and sample evidence above retain their stricter nlink=1 seals.
        [ -f "$p" ] && [ ! -L "$p" ] && canonical "$p" &&
            [ "$("$B" stat -c %u "$p")" = 0 ] || return 1
        case "$p" in
            /run/p0/p1-stock-amd64v1-s32-01/initrd.img) expected_links=2;;
            *) expected_links=1;;
        esac
        [ "$("$B" stat -c %h "$p")" = "$expected_links" ] || return 1
        printf '%s ' "$p"; "$B" stat -c '%d:%i:%s:%Y:%Z:%h' "$p" || return 1
    done
}
case "${1:-}" in
plan) [ "$#" -eq 1 ] || fail arguments
    printf 'check|unmount BACKUP_RECEIPT_SHA. Exact S34 COW only; preserve sample, archive, runtimes and shared inputs.\n'
    printf 'backup_receipt_sha256=%s archive_sha256=%s cow_sha256=%s\n' "$BACKUP_RECEIPT_SHA" "$ARCHIVE_SHA" "$COW_SHA"
    exit 0;;
check|unmount) [ "$#" -eq 2 ] && [ "$2" = "$BACKUP_RECEIPT_SHA" ] || fail backup_receipt_binding;;
*) fail arguments;;
esac
mode=$1
[ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] || fail host_identity
for directory in "$D" "$S" "$E" "$D/cow"; do private_dir "$directory" || fail directory; done
cd / || fail cwd
ulimit -c 0 || fail core_limit
ulimit -v 32768 || fail address_space_limit
closed_s34 && no_guest_process || fail not_quiescent
mount_identity && inventory_seals || fail mount_or_inventory
memory_gate || fail readback_memory
source_identities all && source_hashes all && source_identities all || fail changed_or_unbacked_source
seal "$C" 134164480 "$COW_SHA" && seal "$E/s34-final-01.tar.gz" 842301 "$ARCHIVE_SHA" || fail backup_source_mismatch
protected_before=$(protected_identity) || fail protected_inputs
no_cow_references && closed_s34 && no_guest_process && mount_identity || fail late_reference_or_identity
printf 'S34_COW_OFFLOAD_CHECKED cow_bytes=134164480 cow_blocks=%s backup_receipt_sha256=%s\n' "$("$B" stat -c %b "$C")" "$BACKUP_RECEIPT_SHA"
[ "$mode" = unmount ] || exit 0
record=$D/cow-offload-01
[ ! -e "$record" ] && [ ! -L "$record" ] && "$B" mkdir "$record" || fail record_exists
printf '%s\n' "$protected_before" > "$record/protected.before" || fail record_write
"$B" cat /proc/meminfo > "$record/memory.before" && "$B" cat /proc/mounts > "$record/mounts.before" &&
    "$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$record/start.utc" || fail record_write
printf '%s\n' "$BACKUP_RECEIPT_SHA" > "$record/backup-recheck.sha256" || fail record_write
closed_s34 && no_guest_process && mount_identity && no_cow_references || fail final_guard
"$B" umount "$M" > "$record/umount.stdout" 2> "$record/umount.stderr"
rc=$?
printf '%s\n' "$rc" > "$record/umount.status"
[ "$rc" -eq 0 ] || fail normal_umount_failed
"$B" cat /proc/meminfo > "$record/memory.after" && "$B" cat /proc/mounts > "$record/mounts.after" &&
    "$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$record/end.utc" || fail post_record_write
"$B" awk -v m="$M" '$2==m || index($2,m "/")==1 {bad=1} END {exit(bad)}' /proc/mounts &&
    [ ! -e "$C" ] && [ ! -L "$C" ] || fail still_mounted_or_hidden_file
protected_identity > "$record/protected.after" && "$B" cmp -s "$record/protected.before" "$record/protected.after" || fail changed_protected_inputs
source_identities sample_only && source_hashes sample_only && closed_s34 &&
    seal "$E/s34-final-01.tar.gz" 842301 "$ARCHIVE_SHA" || fail changed_preserved_evidence
printf 'S34_COW_OFFLOADED_NORMAL_UMOUNT record=%s\n' "$record"
memory_gate || fail post_memory
# This does not admit S35. Root must use its unchanged prestage/final guards.
