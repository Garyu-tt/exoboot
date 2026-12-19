B=/p0/busybox; T=/run/p0/p1-offload-2645-01
if [ ! -e "$T/offload_presenter_duplicate_v2.sh" ]; then $B wget -T 20 -O "$T/offload_presenter_duplicate_v2.sh" http://172.31.0.1:26389/offload-2645-presenter-v2/offload_presenter_duplicate_v2.sh; fi
$B sha256sum "$T/offload_presenter_duplicate_v2.sh"
if printf '8492a7366d6bd1eb1ced13b55e96f6f4657b6a4eb8a6521ce5fdb91cb9da494c  %s/s34-cow-offload.sh\n' "$T" | $B sha256sum -c -; then $B sh "$T/s34-cow-offload.sh" check d35a5d09299333bb95cb399e023849becae80569956b76894251c400c2b74c2d; printf 'COW_CHECK_STATUS=%s\n' "$?"; fi
printf 'OFFLOAD_CHECK0133_END\n'

