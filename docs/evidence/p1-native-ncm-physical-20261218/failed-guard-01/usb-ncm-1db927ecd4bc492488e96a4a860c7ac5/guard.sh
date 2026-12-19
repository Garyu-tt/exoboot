#!/p0/busybox sh
# Add one standard NCM function to the accepted RAM-host ACM gadget.
# No address/route/NAT/module/disk change, descriptor write or ACM-link change.
# See native-usb-ncm.md before an operator runs this on a physical host.
set -u
umask 077
export LC_ALL=C

T=${P1_NCM_TEST_ROOT:-}
B=/p0/busybox
if [ -n "$T" ]; then
    # Offline fixtures have a separate path namespace; never redirect to /sys.
    case "$T" in /tmp/exoboot-usb-ncm-test.*) ;; *) exit 2;; esac
    [ -d "$T" ] && [ ! -L "$T" ] || exit 2
    [ "$(cat "$T/.fixture" 2>/dev/null)" = exoboot-usb-ncm-offline-v1 ] || exit 2
    B=$T/bin/busybox
    [ "$("$B" readlink -f "$T")" = "$T" ] || exit 2
fi
P=$T/proc R=$T/run/p0 G=$T/sys/kernel/config/usb_gadget/exoboot-p0
U=$T/sys/class/udc/700d0000.xudc N=$T/sys/class/net S=$R/sample-30
F=$G/functions/ncm.p1 L=$G/configs/c.2/ncm.p1
UDC=700d0000.xudc
SELF=$("$B" readlink -f "$0") || exit 2

die() { printf 'NCM refused: %s\n' "$*" >&2; exit 2; }
hex() { [ "${#1}" -eq "$2" ] && case "$1" in *[!0-9a-f]*) false;; *) true;; esac; }
decimal() {
    [ -n "$1" ] && [ "${#1}" -le 10 ] || return 1
    case "$1" in *[!0-9]*|0[0-9]*) return 1;; esac
}
mac() {
    [ "${#1}" -eq 17 ] || return 1
    printf '%s\n' "$1" | "$B" grep -Eq '^[0-9a-f][26ae](:[0-9a-f]{2}){5}$'
}
sha() { "$B" sha256sum "$1" | "$B" awk '{print $1}'; }
value() {
    [ -f "$1" ] && [ ! -L "$1" ] || return 1
    "$B" head -c 4097 "$1" > "$D/value.$$" || return 1
    [ "$("$B" wc -c < "$D/value.$$")" -le 4096 ] || return 1
    "$B" cat "$D/value.$$"
}
now() {
    "$B" awk 'NR == 1 && $1 ~ /^[0-9]+\.[0-9]+$/ {split($1,a,"."); print a[1]; good=1} END {if (!good) exit 1}' "$P/uptime"
}
set_state() {
    printf '%s\n' "$1" > "$D/state.tmp" && "$B" mv "$D/state.tmp" "$D/state" || return 1
    printf '%s %s\n' "$(now)" "$1" >> "$D/events.log"
}
ram_check() {
    [ -d "$R" ] && [ ! -L "$R" ] && [ "$("$B" readlink -f "$R")" = "$R" ] || return 1
    [ -d "$G" ] && [ "$("$B" readlink -f "$G")" = "$G" ] || return 1
    if [ -n "$T" ]; then
        # /sys/class entries are legitimate symlinks, but every resolved fixture
        # root must remain in this ordinary /tmp namespace.
        for root in "$G" "$U" "$N" "$P"; do
            [ -d "$root" ] || return 1
            resolved=$("$B" readlink -f "$root") || return 1
            case "$resolved" in "$T"/*) ;; *) return 1;; esac
        done
        [ "$("$B" stat -f -c %t "$G")" != 62656570 ] || return 1
        return 0
    fi
    [ "$("$B" id -u)" = 0 ] || return 1
    # Numeric CONFIGFS_MAGIC: accepted BusyBox need not know the %T label.
    [ "$("$B" stat -f -c %t "$G")" = 62656570 ] || return 1
    # The longest covering mount must be RAM, including initramfs rootfs.
    "$B" awk -v p=/run/p0 '
        ($2 == "/" || p == $2 || index(p,$2 "/") == 1) && length($2) > n {n=length($2); t=$3}
        END {exit !(t == "rootfs" || t == "ramfs" || t == "tmpfs")}
    ' "$P/mounts"
}
directory() {
    D=$1
    case "$D" in "$R"/usb-ncm-*) ;; *) die bad_attempt_path;; esac
    nonce=${D##*/usb-ncm-}; hex "$nonce" 32 || die bad_attempt_nonce
    [ "$("$B" readlink -f "$D")" = "$D" ] || die noncanonical_attempt
    [ ! -L "$D" ] || die symlink_attempt
}

# ConfigFS attribute inodes are unpinned and can change on lookup while their
# parent object and value remain unchanged. Preserve attribute type/path/device
# and exact bytes; directories and the ACM link still require device:inode and
# literal link text. UDC is checked separately because it is the sole old
# attribute deliberately written. Unknown nodes/functions/configurations fail.
inventory() {
    out=$1
    "$B" find "$G" -mindepth 1 -maxdepth 7 | "$B" sort > "$D/tree.tmp" || return 1
    [ "$("$B" wc -l < "$D/tree.tmp")" -le 64 ] || return 1
    : > "$out"
    while IFS= read -r path; do
        rel=${path#"$G"/}
        case "$rel" in
            UDC|functions/ncm.p1|functions/ncm.p1/*|configs/c.2/ncm.p1) continue;;
            configs|configs/c.2|configs/c.2/strings|configs/c.2/strings/0x409|functions|functions/acm.GS0|strings|strings/0x409|os_desc)
                [ -d "$path" ] && [ ! -L "$path" ] || return 1
                printf 'dir\t%s\t%s\n' "$rel" "$("$B" stat -c %d:%i "$path")" >> "$out";;
            configs/c.2/acm.GS0)
                [ -L "$path" ] && [ "$("$B" readlink -f "$path")" = "$G/functions/acm.GS0" ] || return 1
                target=$("$B" readlink "$path") || return 1
                case "$target" in *[!A-Za-z0-9_./-]*) return 1;; esac
                printf 'link\t%s\t%s\t%s\n' "$rel" "$("$B" stat -c %d:%i "$path")" "$target" >> "$out";;
            idVendor|idProduct|bcdDevice|bcdUSB|bMaxPacketSize0|bDeviceClass|bDeviceSubClass|bDeviceProtocol|os_desc/use|os_desc/qw_sign|os_desc/b_vendor_code|configs/c.2/MaxPower|configs/c.2/bmAttributes|configs/c.2/strings/0x409/configuration|strings/0x409/serialnumber|strings/0x409/manufacturer|strings/0x409/product|functions/acm.GS0/port_num)
                value "$path" > /dev/null || return 1
                bytes=$("$B" od -An -v -tx1 "$D/value.$$" | "$B" tr -d ' \n') || return 1
                printf 'file\t%s\t%s\t%s\n' "$rel" "$("$B" stat -c %d "$path")" "$bytes" >> "$out";;
            *) printf 'Unexpected configfs node: %s\n' "$rel" >&2; return 1;;
        esac
    done < "$D/tree.tmp"
    # Reject absent nodes too; an empty or partly removed tree cannot pass.
    [ "$("$B" wc -l < "$out")" -eq 28 ] || return 1
    [ "$(value "$G/idVendor")" = 0x0955 ] && [ "$(value "$G/idProduct")" = 0x7020 ] || return 1
    [ "$(value "$G/bcdDevice")" = 0x0002 ] || return 1
    case "$(value "$G/bDeviceClass")" in 0xef|0xEF) ;; *) return 1;; esac
    [ "$(value "$G/bDeviceSubClass")" = 0x02 ] && [ "$(value "$G/bDeviceProtocol")" = 0x01 ] || return 1
    [ "$(value "$G/functions/acm.GS0/port_num")" = 0 ] || return 1
    [ "$(value "$G/os_desc/use")" = 0 ] || return 1
    [ "$(value "$G/strings/0x409/manufacturer")" = Exoboot ] || return 1
    [ "$(value "$G/strings/0x409/product")" = 'Exoboot P0 RAM host' ] || return 1
    [ "$(value "$G/configs/c.2/strings/0x409/configuration")" = ACM ] || return 1
    # The raw DT serial supplies the actual board identity; no invented serial.
    [ "$(value "$G/strings/0x409/serialnumber")" = "$("$B" tr -d '\000' < "$P/device-tree/serial-number")" ] || return 1
}
single_gadget() {
    set -- "$T"/sys/kernel/config/usb_gadget/*
    [ "$#" -eq 1 ] && [ "$1" = "$G" ] && [ -d "$U" ]
}
quiescent() {
    # raw-status is written only after the original bounded launcher waits for
    # its runner. A missing record always refuses, even if kill -0 would fail.
    [ "$("$B" readlink -f "$S")" = "$S" ] || return 1
    [ "$(value "$P/sys/kernel/random/boot_id")" = "$owner_boot" ] || return 1
    [ "$(value "$S/host-boot-id")" = "$owner_boot" ] || return 1
    [ "$(value "$S/runner-pid")" = "$owner_pid" ] || return 1
    raw=$(value "$S/raw-status") || return 1
    decimal "$raw" && [ "$raw" -le 255 ] || return 1
    [ -f "$S/argv.nul" ] && [ ! -L "$S/argv.nul" ] &&
    [ "$("$B" stat -c %s "$S/argv.nul")" -le 65536 ] || return 1
    [ ! -e "$P/$owner_pid" ] || return 1
    # Also refuse another sample which has a live recorded process, including
    # conservative refusal on PID reuse. Never signal or terminate a sample.
    for p in "$R"/sample-*/runner-pid; do
        [ -e "$p" ] || continue
        pid=$(value "$p") || return 1
        decimal "$pid" && [ "$pid" -gt 1 ] || return 1
        [ ! -e "$P/$pid" ] || return 1
    done
}
load_owner() {
    owner_boot=$(value "$D/owner.boot") && owner_pid=$(value "$D/owner.pid") && owner_start=$(value "$D/owner.start") || return 1
    [ "${#owner_boot}" -eq 36 ] || return 1
    case "$owner_boot" in *[!0-9a-f-]*) return 1;; esac
    decimal "$owner_pid" && [ "$owner_pid" -gt 1 ] && decimal "$owner_start" && [ "$owner_start" -gt 0 ] || return 1
    [ "$("$B" awk '{print $1}' "$D/owner.stat")" = "$owner_pid" ] || return 1
    [ "$("$B" sed 's/.*) //' "$D/owner.stat" | "$B" awk '{print $20}')" = "$owner_start" ]
}
sealed() {
    [ -f "$D/snapshot.manifest" ] && [ ! -L "$D/snapshot.manifest" ] || return 1
    [ "$(sha "$D/snapshot.manifest")" = "$expected" ] || return 1
    (cd "$D" && "$B" sha256sum -c snapshot.manifest) > "$D/seal-check.log" 2>&1 || return 1
    load_owner
}
unchanged() {
    inventory "$D/gadget.check.tsv" && "$B" cmp -s "$D/gadget.before.tsv" "$D/gadget.check.tsv" &&
    quiescent && [ "$(sha "$S/raw-status")" = "$(value "$D/sample-status.sha")" ] &&
    [ "$(sha "$S/argv.nul")" = "$(value "$D/sample-argv.sha")" ] && single_gadget
}
evidence() {
    tag=$1
    "$B" cat "$P/uptime" > "$D/$tag.uptime"
    "$B" cat "$P/mounts" > "$D/$tag.mounts"
    "$B" cat "$G/UDC" > "$D/$tag.udc"
    "$B" cat "$U/state" > "$D/$tag.udc-state" 2>&1
    "$B" ls -l "$N" > "$D/$tag.net-list" 2>&1
    if [ -n "${ifname:-}" ]; then
        for a in ifindex address operstate carrier flags statistics/rx_packets statistics/tx_packets; do
            printf '%s\n' "$a"
            "$B" cat "$N/$ifname/$a" 2>&1 || :
        done > "$D/$tag.net-state"
    fi
}
bounded() { "$B" timeout -s TERM -k 1 3 "$B" "$@"; }
attribute() { bounded sh -c 'printf "%s\n" "$2" > "$1"' ncm-write "$1" "$2"; }
release_lock() {
    [ "$(value "$R/usb-ncm-active/owner")" = "$D" ] || return 1
    "$B" rm "$R/usb-ncm-active/owner" && "$B" rmdir "$R/usb-ncm-active"
}
rollback() {
    set_state rolling-back || return 1
    # Never overwrite a different binding or remove an unowned link/function.
    current=$(value "$G/UDC") || return 1
    case "$current" in ''|"$UDC") ;; *) return 1;; esac
    # Refuse before disconnecting a working ACM if another owner changed any
    # original object. A late check alone would strand the changed gadget
    # unbound even though the preexisting serial function was still usable.
    inventory "$D/gadget.rollback-preflight.tsv" &&
        "$B" cmp -s "$D/gadget.before.tsv" "$D/gadget.rollback-preflight.tsv" || return 1
    if [ ! -e "$F" ] && [ ! -L "$F" ] && [ ! -e "$L" ] && [ ! -L "$L" ] && [ "$current" = "$UDC" ]; then
        inventory "$D/gadget.restored.tsv" && "$B" cmp -s "$D/gadget.before.tsv" "$D/gadget.restored.tsv" || return 1
        evidence restored
        release_lock && set_state rolled-back
        return
    fi
    if [ -e "$F" ] || [ -L "$F" ]; then
        [ -d "$F" ] && [ ! -L "$F" ] && [ -f "$D/function.inode" ] &&
        [ "$("$B" stat -c %d:%i "$F")" = "$(value "$D/function.inode")" ] || return 1
    fi
    if [ -e "$L" ] || [ -L "$L" ]; then
        [ -L "$L" ] && [ "$("$B" readlink "$L")" = "$F" ] || return 1
    fi
    [ -z "$current" ] || attribute "$G/UDC" '' || return 1
    if [ -L "$L" ]; then bounded rm "$L" || return 1; fi
    if [ -e "$F" ]; then bounded rmdir "$F" || return 1; fi
    inventory "$D/gadget.rollback.tsv" && "$B" cmp -s "$D/gadget.before.tsv" "$D/gadget.rollback.tsv" || return 1
    attribute "$G/UDC" "$UDC" || return 1
    [ "$(value "$G/UDC")" = "$UDC" ] || return 1
    inventory "$D/gadget.restored.tsv" && "$B" cmp -s "$D/gadget.before.tsv" "$D/gadget.restored.tsv" || return 1
    evidence restored
    release_lock && set_state rolled-back
}
cleanup() {
    trap - EXIT
    # Cleanup contains its own bounded writes. A second operator/watchdog TERM
    # must not kill this shell between UDC detach and restoring the ACM bind.
    trap '' HUP INT TERM
    if [ "${dirty:-0}" = 1 ] && [ "${retained:-0}" = 0 ]; then
        if rollback; then dirty=0; else set_state rollback-failed; fi
    elif [ "${retained:-0}" = 0 ] && [ "$mode" = _restore ]; then
        set_state restore-refused
    elif [ "${retained:-0}" = 0 ]; then
        set_state refused-before-mutation
        release_lock || :
    fi
    printf '%s\n' "${reason:-worker-exit}" > "$D/${mode#_}.result-reason"
    "$B" cat "$P/uptime" > "$D/${mode#_}.end.uptime"
}
candidate() {
    unchanged && [ "$(value "$G/UDC")" = "$UDC" ] || return 1
    [ -L "$L" ] && [ "$("$B" readlink "$L")" = "$F" ] || return 1
    [ "$("$B" stat -c %d:%i "$F")" = "$(value "$D/function.inode")" ] || return 1
    [ "$(value "$F/dev_addr")" = "$dev_mac" ] && [ "$(value "$F/host_addr")" = "$host_mac" ] || return 1
    [ "$(value "$F/ifname")" = "$ifname" ] && [ "$(value "$N/$ifname/address")" = "$dev_mac" ] || return 1
}

[ "$#" -ge 2 ] || die 'capture|start|confirm|rollback ATTEMPT ...'
mode=$1; shift; directory "$1"; shift
ram_check || die ram_or_configfs_check
case "$mode" in
capture)
    [ "$#" -eq 5 ] || die 'capture ATTEMPT BOOT_ID S30_PID S30_STARTTIME ORIGINAL_PROCESS_STAT ORIGINAL_STAT_SHA256'
    [ ! -e "$D" ] || die attempt_already_exists
    "$B" mkdir "$D" || die create_attempt
    printf '%s\n' "$1" > "$D/owner.boot"; printf '%s\n' "$2" > "$D/owner.pid"; printf '%s\n' "$3" > "$D/owner.start"
    case "$4" in "$R"/*) ;; *) die stat_must_be_in_ram;; esac
    [ "$("$B" readlink -f "$4")" = "$4" ] && hex "$5" 64 || die invalid_stat_input
    [ -f "$4" ] && [ ! -L "$4" ] && [ "$("$B" stat -c %s "$4")" -le 4096 ] || die invalid_stat_input
    [ "$(sha "$4")" = "$5" ] || die historical_stat_hash_mismatch
    "$B" cp "$4" "$D/owner.stat" || die copy_stat
    load_owner || die bad_owner_identity
    "$B" cp "$SELF" "$D/guard.sh" || die copy_guard
    now > "$D/captured.uptime"
    evidence before
    single_gadget && inventory "$D/gadget.before.tsv" || die unexpected_gadget_layout
    [ ! -e "$F" ] && [ ! -L "$F" ] && [ ! -e "$L" ] && [ ! -L "$L" ] || die ncm_already_present
    [ "$(value "$G/UDC")" = "$UDC" ] || die wrong_binding
    quiescent || die sample_not_quiescent
    sha "$S/raw-status" > "$D/sample-status.sha"
    sha "$S/argv.nul" > "$D/sample-argv.sha"
    (cd "$D" && "$B" sha256sum guard.sh owner.boot owner.pid owner.start owner.stat captured.uptime gadget.before.tsv before.udc sample-status.sha sample-argv.sha) > "$D/snapshot.manifest" || die seal_snapshot
    set_state captured
    printf 'snapshot_sha256=%s\n' "$(sha "$D/snapshot.manifest")"
    ;;
start)
    [ "$#" -eq 4 ] || die 'start ATTEMPT SNAPSHOT_SHA DEV_MAC HOST_MAC DEADLINE_SECONDS'
    expected=$1 dev_mac=$2 host_mac=$3 ttl=$4
    hex "$expected" 64 && mac "$dev_mac" && mac "$host_mac" && [ "$dev_mac" != "$host_mac" ] || die bad_start_identity
    decimal "$ttl" && [ "$ttl" -le 600 ] && [ "$ttl" -ge 15 ] || { [ -n "$T" ] && decimal "$ttl" && [ "$ttl" -ge 1 ] && [ "$ttl" -le 600 ]; } || die bad_deadline
    sealed && unchanged || die changed_snapshot_or_sample
    [ "$(value "$G/UDC")" = "$UDC" ] && [ ! -e "$F" ] && [ ! -L "$L" ] || die changed_initial_state
    captured=$(value "$D/captured.uptime"); current=$(now)
    decimal "$captured" && decimal "$current" && [ "$current" -ge "$captured" ] && [ "$((current - captured))" -le 300 ] || die stale_snapshot
    "$B" mkdir "$D/start-once" || die start_already_attempted
    "$B" mkdir "$R/usb-ncm-active" || die another_guard_active
    printf '%s\n' "$D" > "$R/usb-ncm-active/owner"
    printf '%s\n' "$expected" > "$D/request.sha"; printf '%s\n' "$dev_mac" > "$D/request.dev-mac"
    printf '%s\n' "$host_mac" > "$D/request.host-mac"; printf '%s\n' "$ttl" > "$D/request.ttl"
    # HUP is ignored before exec; all fds are detached from the serial terminal.
    (trap '' HUP; exec "$B" setsid "$B" sh "$D/guard.sh" _worker "$D") < /dev/null >> "$D/worker.log" 2>&1 &
    printf 'Guard requested; RAM evidence: %s\n' "$D"
    ;;
_worker|_restore)
    [ "$#" -eq 0 ] || die worker_args
    trap '' HUP
    dirty=0 retained=0 reason=preflight-refused ifname=''
    trap cleanup EXIT
    trap 'reason=worker-signal; exit 3' INT TERM
    expected=$(value "$D/request.sha"); dev_mac=$(value "$D/request.dev-mac"); host_mac=$(value "$D/request.host-mac"); ttl=$(value "$D/request.ttl")
    hex "$expected" 64 && mac "$dev_mac" && mac "$host_mac" && [ "$dev_mac" != "$host_mac" ] || exit 3
    decimal "$ttl" && [ "$ttl" -ge 1 ] && [ "$ttl" -le 600 ] || exit 3
    [ -n "$T" ] || [ "$ttl" -ge 15 ] || exit 3
    [ "$(value "$R/usb-ncm-active/owner")" = "$D" ] || exit 3
    # Real process/session checks are also used in the offline fixture.
    process=${mode#_}
    "$B" sed 's/.*) //' "/proc/$$/stat" > "$D/$process.stat-tail"
    [ "$("$B" awk '{print $4}' "$D/$process.stat-tail")" = "$$" ] &&
    [ "$("$B" awk '{print $5}' "$D/$process.stat-tail")" = 0 ] &&
    [ "$("$B" readlink "/proc/$$/fd/0")" = /dev/null ] || exit 3
    printf '%s\n' "$$" > "$D/$process.pid"
    "$B" cat "/proc/$$/stat" > "$D/$process.stat"
    "$B" cat "/proc/$$/status" > "$D/$process.status"
    "$B" ls -l "/proc/$$/fd" > "$D/$process.fds"
    set_state preflight
    sealed && unchanged || exit 3
    [ "$(sha "$SELF")" = "$(sha "$D/guard.sh")" ] || exit 3
    # Check the applets/timeout before losing the control transport.
    bounded true || exit 3
    if [ "$mode" = _restore ]; then
        ifname=$(value "$D/interface") || exit 3
        candidate || exit 3
        reason=operator-restore dirty=1
        exit 0
    fi
    captured=$(value "$D/captured.uptime"); current=$(now)
    decimal "$captured" && decimal "$current" && [ "$current" -ge "$captured" ] && [ "$((current - captured))" -le 300 ] || exit 3
    started=$(now); deadline=$((started + ttl)); printf '%s\n' "$deadline" > "$D/deadline.uptime"
    "$B" sleep 1
    unchanged && [ "$(value "$G/UDC")" = "$UDC" ] && [ ! -e "$F" ] && [ ! -L "$L" ] || exit 3
    reason=apply-failed dirty=1
    set_state detaching
    attribute "$G/UDC" '' || exit 3
    bounded mkdir "$F" || exit 3
    "$B" stat -c %d:%i "$F" > "$D/function.inode" || exit 3
    attribute "$F/dev_addr" "$dev_mac" && attribute "$F/host_addr" "$host_mac" || exit 3
    bounded ln -s "$F" "$L" || exit 3
    inventory "$D/gadget.added.tsv" && "$B" cmp -s "$D/gadget.before.tsv" "$D/gadget.added.tsv" || exit 3
    set_state rebinding
    attribute "$G/UDC" "$UDC" || exit 3
    ifname=$(value "$F/ifname") || exit 3
    case "$ifname" in usb*) n=${ifname#usb}; decimal "$n" || exit 3;; *) exit 3;; esac
    printf '%s\n' "$ifname" > "$D/interface"
    candidate || exit 3
    evidence rebound
    set_state waiting-for-host
    reason=confirmation-timeout
    # Both an uptime deadline and an iteration cap bound the userspace loop.
    count=0; cap=$((ttl * 5 + 1)); challenge=''
    while [ "$count" -lt "$cap" ]; do
        current=$(now) || exit 3
        [ "$current" -lt "$deadline" ] || break
        if [ -e "$D/rollback.request" ]; then reason=operator-rollback; break; fi
        if [ -z "$challenge" ] && [ "$(value "$U/state")" = configured ]; then
            challenge=$("$B" tr -d '-' < "$P/sys/kernel/random/uuid") || exit 3
            hex "$challenge" 32 || exit 3
            printf '%s\n' "$challenge" > "$D/challenge"
            printf 'Confirm recovered ACM plus the new Windows NCM enumeration with nonce %s\n' "$challenge" >> "$D/events.log"
        fi
        if [ -f "$D/confirm.request" ]; then
            [ -n "$challenge" ] && [ "$("$B" sed -n '1p' "$D/confirm.request")" = "$challenge" ] || exit 3
            host_sha=$("$B" sed -n '2p' "$D/confirm.request"); hex "$host_sha" 64 || exit 3
            [ "$("$B" wc -l < "$D/confirm.request")" -eq 2 ] || exit 3
            candidate && [ "$(value "$U/state")" = configured ] || exit 3
            [ "$(now)" -lt "$deadline" ] || break
            evidence confirmed
            retained=1 reason=explicit-host-confirmation
            set_state retained
            exit 0
        fi
        "$B" sleep 0.2
        count=$((count + 1))
    done
    exit 3
    ;;
confirm)
    [ "$#" -eq 2 ] || die 'confirm ATTEMPT POST_REBIND_NONCE WINDOWS_RECEIPT_SHA256'
    hex "$1" 32 && hex "$2" 64 || die bad_confirmation
    [ "$(value "$D/state")" = waiting-for-host ] && [ "$(value "$D/challenge")" = "$1" ] || die wrong_confirmation_phase_or_nonce
    [ "$(value "$U/state")" = configured ] || die host_not_configured
    expected_tty=$T/dev/ttyGS0
    [ -z "$T" ] || expected_tty=$("$B" readlink -f "$expected_tty")
    [ "$("$B" tty)" = "$expected_tty" ] || die confirmation_requires_recovered_acm
    [ "$(now)" -lt "$(value "$D/deadline.uptime")" ] || die confirmation_expired
    "$B" mkdir "$D/confirmation-once" || die confirmation_already_attempted
    printf '%s\n%s\n' "$1" "$2" > "$D/confirm.tmp"
    "$B" cat "/proc/$$/stat" > "$D/confirmation.stat"
    "$B" tty > "$D/confirmation.tty"
    now > "$D/confirmation.uptime"
    "$B" mv "$D/confirm.tmp" "$D/confirm.request" || die confirmation_write
    printf 'Confirmation submitted; inspect state before relying on retention.\n'
    ;;
rollback)
    [ "$#" -eq 1 ] && hex "$1" 32 && [ "$(value "$D/challenge")" = "$1" ] || die bad_rollback_nonce
    case "$(value "$D/state")" in
        waiting-for-host) printf '%s\n' "$1" > "$D/rollback.request";;
        retained)
            expected=$(value "$D/request.sha")
            sealed && unchanged || die restore_preflight
            [ "$(value "$R/usb-ncm-active/owner")" = "$D" ] || die restore_owner
            "$B" mkdir "$D/restore-once" || die restore_already_attempted
            (trap '' HUP; exec "$B" setsid "$B" sh "$D/guard.sh" _restore "$D") < /dev/null >> "$D/restore.log" 2>&1 &
            ;;
        *) die rollback_requires_pending_or_retained_guard;;
    esac
    printf 'Rollback requested; inspect state for the verified result.\n'
    ;;
*) die unknown_mode;;
esac
