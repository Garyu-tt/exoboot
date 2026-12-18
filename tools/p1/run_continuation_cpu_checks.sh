#!/p0/busybox sh
# Run only the staged static CPU tests; no guest disk or display action.
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-cpu-resume-bbd0941-01
[ "$("$B" uname -m)" = aarch64 ] || exit 2
[ "$("$B" cat /proc/sys/kernel/random/boot_id)" = 6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6 ] || exit 2
cd "$D" || exit 2
[ ! -e results.tsv ] && "$B" mkdir logs || exit 2
printf '%s\n' "$$" > runner.pid
"$B" cat "/proc/$$/stat" > runner.stat
"$B" date -u > start.utc
"$B" sha256sum -c SHA256SUMS > verification.log 2>&1 || exit 2
run_case() {
    name=$1
    shift
    if "$B" timeout -k 5 180 "./bin/$name" "$@" >"logs/$name.log" 2>&1; then code=0; else code=$?; fi
    printf '%s\t%s\n' "$name" "$code" >> results.tsv
}
run_case x64-x87-arithmetic 43686b46d898218442200fd124d065e98f816b74d8e65abf67a1332d0974a36f fe6f40faea2dec0ece10ee51719ad368649c642949a2c880ba4abd932fb66bbe
run_case x64-sse-unmasked 8229f8e44bdc42ddfd9f0523be34405c34b041618201f1d91597774332b768eb
run_case x64-x87-environment
run_case x64-mmx-memory
run_case x64-mmx-lock
"$B" date -u > end.utc
"$B" sha256sum results.tsv logs/*.log > result-sha256.txt
"$B" awk 'BEGIN{n=0;bad=0} {n++; if($2!=0)bad=1} END{if(n!=5)bad=1;print bad;exit bad}' results.tsv > final-status
