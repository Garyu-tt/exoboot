#!/p0/busybox sh
# Remove only an exact duplicate raw tar after verified off-device backups.
set -eu
umask 077
B=/p0/busybox
P=/run/p0/p1-a6a743
T=$P/native-presenter-physical-01.tar
Z=$P/native-presenter-physical-02.tgz
R=$P/presenter-tar-offload-2645-01
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
TSHA=1dec55f5b200bbc4ffa889d511f8eca857cae3f2035428b12e539af5b81c2add
ZSHA=213cf25821d1bc02de933f999b84786bbcb798b04abcd25974f60dfac36f064f
fail() { printf 'PRESENTER_OFFLOAD_REFUSED %s\n' "$1" >&2; exit 2; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2 {print $1; n++} END {exit(n!=1)}'; }
identity() { "$B" stat -c '%d:%i:%s:%h:%u:%a:%Y:%Z' "$1"; }
closed() {
    S=/run/p0/p1-stock-amd64v1-s34-01/sample-34
    [ "$("$B" cat /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
      [ "$("$B" cat "$S/raw-status")" = 3 ] &&
      [ "$("$B" cat "$S/end.utc")" = 2026-12-19T02:08:47Z ] || return 1
    for n in runner-pid supervisor-pid memory-observer.pid launcher-pid; do
      p=$("$B" cat "$S/$n") || return 1
      case "$p" in ''|*[!0-9]*) return 1;; esac
      [ "$p" -gt 1 ] && [ ! -e "/proc/$p" ] || return 1
    done
}
unreferenced() {
    for p in /proc/[0-9]*; do
      [ -d "$p" ] || continue
      if ! "$B" awk -v target="$T" 'index($0,target) || ($4 ~ /^0+:0*1$/ && $5==16648) {bad=1} END {exit(bad)}' "$p/maps" 2>/dev/null; then
        [ ! -d "$p" ] && continue
        return 1
      fi
      for fd in "$p"/fd/*; do
        [ -L "$fd" ] || continue
        dest=$("$B" readlink "$fd" 2>/dev/null) || { [ ! -L "$fd" ] && continue; return 1; }
        [ "$dest" != "$T" ] && [ "$dest" != "$T (deleted)" ] || return 1
        key=$("$B" stat -L -c '%d:%i' "$fd" 2>/dev/null) || { [ ! -L "$fd" ] && continue; return 1; }
        [ "$key" != 1:16648 ] || return 1
      done
    done
}
[ "$#" -eq 1 ] && [ "$1" = run ] || fail arguments
[ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] && closed || fail host
for f in "$T" "$Z"; do [ -f "$f" ] && [ ! -L "$f" ] && [ "$("$B" readlink -f "$f")" = "$f" ] || fail path; done
[ "$("$B" stat -c '%d:%i:%s:%h:%u:%a' "$T")" = 1:16648:59035648:1:0:644 ] || fail tar_identity
[ "$("$B" stat -c '%d:%i:%s:%h:%u:%a' "$Z")" = 1:15073:165202:1:0:644 ] || fail gzip_identity
before=$(identity "$T"); zbefore=$(identity "$Z")
[ "$(sha "$T")" = "$TSHA" ] && [ "$(sha "$Z")" = "$ZSHA" ] || fail hash
"$B" gzip -t "$Z" || fail gzip_crc
[ "$("$B" gzip -dc "$Z" | "$B" sha256sum | "$B" awk '{print $1}')" = "$TSHA" ] || fail tar_content
[ "$("$B" gzip -dc "$Z" | "$B" wc -c)" -eq 59035648 ] || fail tar_size
closed && unreferenced && [ "$(identity "$T")" = "$before" ] && [ "$(identity "$Z")" = "$zbefore" ] || fail changed_or_used
[ ! -e "$R" ] && [ ! -L "$R" ] && "$B" mkdir "$R" || fail record_reuse
printf '%s\n' "$before" > "$R/tar.identity.before"
printf '%s\n' "$zbefore" > "$R/compressed.identity.before"
printf '%s\n' "$TSHA" > "$R/tar.sha256"
printf '%s\n' "$ZSHA" > "$R/compressed.sha256"
printf 'Verified same compressed and decompressed bytes on owner laptop p1-native09-control-2645-01/presenter-backup.tgz and Git repository evidence.\n' > "$R/off-device-backup.txt"
"$B" cat /proc/meminfo > "$R/memory.before"
"$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$R/start.utc"
closed && unreferenced && [ "$(identity "$T")" = "$before" ] && [ "$(sha "$T")" = "$TSHA" ] || fail final_guard
"$B" rm "$T"
[ ! -e "$T" ] && [ "$(identity "$Z")" = "$zbefore" ] && [ "$(sha "$Z")" = "$ZSHA" ] || fail postcheck
"$B" cat /proc/meminfo > "$R/memory.after"
"$B" date -u '+%Y-%m-%dT%H:%M:%SZ' > "$R/end.utc"
printf 'PRESENTER_DUPLICATE_TAR_OFFLOADED bytes=59035648 record=%s\n' "$R"
