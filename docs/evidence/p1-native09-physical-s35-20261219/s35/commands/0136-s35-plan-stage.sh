B=/p0/busybox; D=/run/p0/p1-stock-amd64v1-s35-01; U=http://172.31.0.1:26385/native09-904c7d93a7c35be1
umask 077
if [ ! -e "$D" ] && [ ! -L "$D" ] && $B mkdir "$D"; then $B wget -T 20 -O "$D/launcher.sh" "$U/launch_stock_compressed_s35.sh" && $B wget -T 20 -O "$D/admission.awk" "$U/admission.awk" && $B chmod 700 "$D/launcher.sh" && $B sha256sum "$D/launcher.sh" "$D/admission.awk"; fi
printf 'S35_STAGE0136_END\n'

