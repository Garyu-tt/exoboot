B=/p0/busybox; T=/run/p0/p1-offload-2645-01
if [ ! -e "$T/cow-unmount.status" ] && printf '8492a7366d6bd1eb1ced13b55e96f6f4657b6a4eb8a6521ce5fdb91cb9da494c  %s/s34-cow-offload.sh\n' "$T" | $B sha256sum -c -; then $B sh "$T/s34-cow-offload.sh" unmount d35a5d09299333bb95cb399e023849becae80569956b76894251c400c2b74c2d > "$T/cow-unmount.stdout" 2> "$T/cow-unmount.stderr"; printf '%s\n' "$?" > "$T/cow-unmount.status"; $B cat "$T/cow-unmount.status" "$T/cow-unmount.stdout" "$T/cow-unmount.stderr"; fi
printf 'COW_OFFLOAD0134_END\n'

