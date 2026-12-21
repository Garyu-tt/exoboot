B=/p0/busybox; T=/run/p0/p1-offload-2645-01
if [ ! -e "$T/presenter-offload.status" ] && printf '81764f37441a65969093a2ad14bd5c4eb6a94fe5157f92b0d84bbb5d15509bab  %s/offload_presenter_duplicate_v2.sh\n' "$T" | $B sha256sum -c -; then $B sh "$T/offload_presenter_duplicate_v2.sh" run > "$T/presenter-offload.stdout" 2> "$T/presenter-offload.stderr"; printf '%s\n' "$?" > "$T/presenter-offload.status"; $B cat "$T/presenter-offload.status" "$T/presenter-offload.stdout" "$T/presenter-offload.stderr"; fi
$B grep -E '^(MemFree:|CmaFree:|SwapTotal:)' /proc/meminfo
printf 'PRESENTER_OFFLOAD0135_END\n'

