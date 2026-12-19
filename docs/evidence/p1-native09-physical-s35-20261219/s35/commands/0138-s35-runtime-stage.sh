B=/p0/busybox; D=/run/p0/p1-stock-amd64v1-s35-01; A=$D/integrated-runtime-arm64-addon.tar.gz
if [ "$($B cat "$D/prestage0137.status")" = 0 ] && [ ! -e "$A" ] && [ ! -e "$D/runtime" ]; then $B wget -T 30 -O "$A" http://172.31.0.1:26385/native09-904c7d93a7c35be1/integrated-runtime-arm64-addon.tar.gz && printf '278c65edcb655ac17908334469bb48de0625dbfa62116edc37cc10dce8516093  %s\n' "$A" | $B sha256sum -c - && $B mkdir "$D/runtime" && $B tar -xzf "$A" -C "$D/runtime" && (cd "$D/runtime" && $B sha256sum -c SHA256SUMS) > "$D/extract0138.log" 2>&1; printf '%s\n' "$?" > "$D/extract0138.status"; $B cat "$D/extract0138.status" "$D/extract0138.log"; fi
printf 'S35_RUNTIME0138_END\n'

