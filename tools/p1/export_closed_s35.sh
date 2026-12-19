#!/p0/busybox sh
# Explicit root invocation only. Creates a bounded archive; never serves/deletes it.
# Reuses the successful S32 explicit-name tar form; BusyBox here has no tar -T.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-amd64v1-s35-01
S=$D/sample-35
E=$D/export-final-01
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
# Actual S35 outcome is unknown at preparation time. Never infer these values.
RAW=
END=
R=$D/runtime/bin/linux_direct16
SOURCE=df4adc4b074d9fbe96ec29cff298e11bec175c58
SOURCE_TREE=c96942e46fef49eeeed87a64275fe843457df393
RUNTIME_SHA=fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b
MANIFEST_SHA=a615eb14384ad9b7face6bab530c71b162cd7ecb8d73121952c82be7dc684900
LAUNCHER_SHA=811043cfe91449e8c4eea65c2b2be1dcc3d86b822282222a033946882be19583
COW_MOUNT=$D/cow/tmpfs
fail() { printf 'S35_EXPORT_REFUSED %s\n' "$1" >&2; exit 2; }
regular() { [ -f "$1" ] && [ ! -L "$1" ] && [ "$("$B" readlink -f "$1")" = "$1" ] && [ "$("$B" stat -c '%u:%h' "$1")" = 0:1 ]; }
value() { regular "$1" && "$B" cat "$1"; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {print $1; n++} END {exit(n!=1)}'; }
source_provenance() {
    regular "$R" && [ "$(sha "$R")" = "$RUNTIME_SHA" ] &&
        regular "$S/launcher.sh" && [ "$(sha "$S/launcher.sh")" = "$LAUNCHER_SHA" ] &&
        [ "$(value "$S/launcher.sha256")" = "$LAUNCHER_SHA" ] &&
        regular "$S/runtime-manifest.json" && [ "$(sha "$S/runtime-manifest.json")" = "$MANIFEST_SHA" ] || return 1
    "$B" grep -Fx "  \"skrillex_commit\": \"$SOURCE\"," "$S/runtime-manifest.json" >/dev/null &&
        "$B" grep -Fx "  \"skrillex_tree\": \"$SOURCE_TREE\"," "$S/runtime-manifest.json" >/dev/null || return 1
    regular "$S/final-inputs.sha256" || return 1
    # The pinned launcher writes these five hashes after guest completion.
    # Compare its complete record without re-reading the 682 MiB original base.
    printf '%s  %s\n' \
        "$RUNTIME_SHA" "$R" \
        de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b /run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1 \
        fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be /run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic \
        fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874 /run/p0/p1-stock-amd64v1-s32-01/initrd.img \
        91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f /run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz |
        "$B" cmp -s - "$S/final-inputs.sha256"
}
cow_ready() {
    [ -d "$COW_MOUNT" ] && [ ! -L "$COW_MOUNT" ] &&
        [ "$("$B" readlink -f "$COW_MOUNT")" = "$COW_MOUNT" ] &&
        [ "$("$B" stat -c '%u:%a' "$COW_MOUNT")" = 0:700 ] &&
        [ "$("$B" stat -f -c '%t:%s:%b' "$COW_MOUNT")" = 1021994:4096:32768 ] &&
        [ "$("$B" stat -c '%d:%i' "$COW_MOUNT")" = "$(value "$S/cow-mount.inode")" ] || return 1
    "$B" awk -v target="$COW_MOUNT" '
        $2==target {
            found++; if($3!="tmpfs") bad=1
            count=split($4,a,","); for(i=1;i<=count;i++) option[a[i]]=1
            if(!option["rw"] || !option["nosuid"] || !option["nodev"] || !option["noexec"]) bad=1
        }
        END {exit(found!=1 || bad)}' /proc/mounts
}
closed() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
        [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
        [ "$(value "$S/host-boot-id")" = "$BOOT" ] &&
        [ "$(value "$S/start.utc")" = 2026-12-19T13:42:15Z ] &&
        [ "$(value "$S/raw-status")" = "$RAW" ] && [ "$(value "$S/end.utc")" = "$END" ] &&
        [ "$(value "$S/runner-pid")" = 24167 ] &&
        regular "$S/runner-start.stat" &&
        [ "$("$B" awk '{print $1}' "$S/runner-start.stat")" = 24167 ] &&
        [ "$("$B" sed 's/.*) //' "$S/runner-start.stat" | "$B" awk '{print $20}')" = 14055166 ] || return 1
    for name in runner-pid supervisor-pid memory-observer.pid launcher-pid; do
        pid=$(value "$S/$name") || return 1
        case "$pid" in ''|*[!0-9]*|0) return 1;; esac
        [ ! -e "/proc/$pid" ] || return 1
    done
    regular "$S/completion.json" && regular "$S/supervisor.stdout" &&
        printf '{"schema":"p1-s35-completion-v1","runner_raw_status":%s,"guest_acceptance_claimed":false,"kde_claimed":false,"frame_evidence":"raw native-presenter producer/consumer lines in runner.log"}\n' "$RAW" |
            "$B" cmp -s - "$S/completion.json" &&
        "$B" grep -Fx "S35_COMPLETE raw_status=$RAW" "$S/supervisor.stdout" >/dev/null &&
        source_provenance && cow_ready
}
source_seals() {
    while IFS= read -r name; do
        regular "$D/$name" || return 1
        digest=$("$B" sha256sum "$D/$name") || return 1
        printf '%s  %s\n' "${digest%% *}" "$name"
    done < "$E/files.txt"
}
# Reading a sparse tmpfs COW can materialize resident zero pages. Record the
# allocation separately; content, device/inode, size, mtime/ctime and link count
# must stay exact. The 432MiB gate reserves full COW materialization as in S33.
source_allocations() {
    while IFS= read -r name; do
        printf '%s ' "$name"
        "$B" stat -c '%b' "$D/$name" || return 1
    done < "$E/files.txt"
}
source_identities() {
    while IFS= read -r name; do
        printf '%s ' "$name"
        "$B" stat -c '%d:%i:%s:%Y:%Z:%h' "$D/$name" || return 1
    done < "$E/files.txt"
}
if [ "$#" -eq 1 ] && [ "$1" = plan ]; then
    printf 'S35: archive %s/s35-final-01.tar.gz only after observed closure; supply archive RAW END_UTC. No server/deletion.\n' "$E"
    exit 0
fi
[ "$#" -eq 3 ] && [ "$1" = archive ] || fail arguments
RAW=$2
END=$3
case "$RAW" in ''|*[!0-9]*) fail raw_status;; esac
[ "$RAW" -le 255 ] && [ "$RAW" = "$("$B" printf '%d' "$RAW")" ] || fail raw_status
printf '%s\n' "$END" | "$B" grep -Eq '^20[0-9]{2}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z$' || fail end_utc
closed || fail s35_not_closed
for dir in "$D" "$S"; do
    [ -d "$dir" ] && [ ! -L "$dir" ] && [ "$("$B" readlink -f "$dir")" = "$dir" ] &&
        [ "$("$B" stat -c '%u:%a' "$dir")" = 0:700 ] || fail directory
done
[ ! -e "$E" ] && [ ! -L "$E" ] && "$B" mkdir "$E" || fail export_reuse
"$B" cat /proc/meminfo > "$E/memory.before" || fail memory_snapshot
"$B" awk '$1=="MemFree:" {f=$2;nf++} $1=="CmaFree:" {c=$2;nc++} $1=="SwapTotal:" {s=$2;ns++}
    END {exit(nf!=1 || nc!=1 || ns!=1 || s!=0 || f<c || f-c<432*1024)}' "$E/memory.before" || fail memory
links=$("$B" find "$S" -type l) && [ -z "$links" ] || fail source_link
(cd "$D" && "$B" find sample-35 -type f) > "$E/files.unsorted" || fail source_inventory
"$B" sort "$E/files.unsorted" > "$E/files.txt" || fail source_inventory
printf 'cow/tmpfs/root.cow\n' >> "$E/files.txt"
"$B" awk '($0 !~ /^sample-35\/[A-Za-z0-9_.\/-]+$/ && $0!="cow/tmpfs/root.cow") || $0 ~ /(^|\/)\.\.?($|\/)/ || seen[$0]++ {bad=1}
    END {exit(bad || NR<40 || NR>256)}' "$E/files.txt" || fail file_names
while IFS= read -r name; do
    regular "$D/$name" || fail source_type
    printf '%s ' "$name"; "$B" stat -c %s "$D/$name" || fail source_size
done < "$E/files.txt" > "$E/source.sizes"
"$B" awk 'NF!=2 || $2!~/^[0-9]+$/ {bad=1} {total+=$2}
    $1=="cow/tmpfs/root.cow" {cow=$2;nc++}
    END {exit(bad || nc!=1 || cow<=0 || cow>128*1048576 || total>160*1048576)}' "$E/source.sizes" || fail source_bound
source_seals > "$E/source.sha256" || fail source_hash
source_identities > "$E/source.identity" && source_allocations > "$E/source.allocation" || fail source_identity
closed || fail changed_s35
(
    set -f
    cd "$D" || exit 2
    "$B" tar -cf - $("$B" cat "$E/files.txt") \
        export-final-01/files.txt export-final-01/source.sha256 \
        export-final-01/source.sizes export-final-01/source.identity export-final-01/source.allocation
    printf '%s\n' "$?" > "$E/tar.status"
) | "$B" gzip > "$E/s35-final-01.tar.gz.partial"
gzip_status=$?
printf '%s\n' "$gzip_status" > "$E/gzip.status"
[ "$gzip_status" = 0 ] && [ "$(value "$E/tar.status")" = 0 ] || fail archive_command
"$B" gzip -t "$E/s35-final-01.tar.gz.partial" || fail archive_crc
source_seals > "$E/source.after.sha256" && source_identities > "$E/source.after.identity" &&
    source_allocations > "$E/source.after.allocation" || fail after_seal
"$B" cmp -s "$E/source.sha256" "$E/source.after.sha256" &&
    "$B" cmp -s "$E/source.identity" "$E/source.after.identity" && closed || fail source_changed
"$B" mv "$E/s35-final-01.tar.gz.partial" "$E/s35-final-01.tar.gz" || fail archive_publish
"$B" sha256sum "$E/s35-final-01.tar.gz" > "$E/archive.sha256" || fail archive_hash
"$B" stat -c %s "$E/s35-final-01.tar.gz" > "$E/archive.bytes" || fail archive_size
"$B" cat /proc/meminfo > "$E/memory.after" || fail memory_snapshot
printf 'S35_ARCHIVE_READY\n'; "$B" cat "$E/archive.sha256" "$E/archive.bytes"
