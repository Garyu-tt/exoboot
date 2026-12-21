# Read-only check after the one S36 mount and immediately before the runner.
# B is the verified BusyBox binary. D, COW_MOUNT and COW come from the launcher.
s36_empty_cow() (
    [ "$#" -eq 0 ] && [ -n "${B-}" ] &&
        [ "${D-}" = /run/p0/p1-stock-amd64v1-s36-01 ] &&
        [ "${COW_MOUNT-}" = "$D/cow/tmpfs" ] &&
        [ "${COW-}" = "$COW_MOUNT/root.cow" ] || exit 1
    LC_ALL=C
    export LC_ALL
    for path in "$D" "$D/cow" "$COW_MOUNT"; do
        [ -d "$path" ] && [ ! -L "$path" ] || exit 1
        canonical=$("$B" readlink -f "$path") && [ "$canonical" = "$path" ] || exit 1
        owner=$("$B" stat -c '%u:%a' "$path") && [ "$owner" = 0:700 ] || exit 1
    done
    [ ! -e "$COW" ] && [ ! -L "$COW" ] || exit 1
    parent=$("$B" stat -c %d "$D/cow") || exit 1
    outer=$("$B" stat -c %d "$D") && [ "$outer" = "$parent" ] || exit 1
    identity=$("$B" stat -c '%d:%i:%u:%a' "$COW_MOUNT") || exit 1
    fmt='%t:%s:%S:%b:%f:%a:%c:%d'
    space=$("$B" stat -f -c "$fmt" "$COW_MOUNT") || exit 1
    "$B" awk -v target="$COW_MOUNT" -v parent="$parent" -v ident="$identity" -v space="$space" '
      function pos(s) { return s ~ /^[1-9][0-9]*$/ && length(s)<=12 }
      function flags(text,per_mount,   a,n,i) {
          n=split(text,a,",")
          for(i=1;i<=n;i++) {
              if(a[i]=="" || a[i] ~ /^(ro|dev|suid|exec|bind|rbind)$/) return 0
              if(++opt[per_mount,a[i]]!=1) return 0
          }
          return opt[per_mount,"rw"] && (!per_mount || (opt[1,"nodev"] && opt[1,"nosuid"] && opt[1,"noexec"]))
      }
      BEGIN {
          if(!pos(parent) || ident !~ /^[1-9][0-9]*:[1-9][0-9]*:0:700$/ ||
             split(ident,id,":")!=4 || !pos(id[1]) || !pos(id[2]) || id[1]+0==parent+0) bad=1
          if(space !~ /^1021994:4096:4096:32768:32768:32768:[1-9][0-9]*:[1-9][0-9]*$/ ||
             split(space,fs,":")!=8 || !pos(fs[7]) || !pos(fs[8]) || fs[8]+0>fs[7]+0) bad=1
      }
      {
          if(NF<10 || !pos($1) || !pos($2) || $3 !~ /^[0-9]+:[0-9]+$/) bad=1
          mounts[$3]++
          if(index($5,target "/")==1) bad=1
          if($5!=target) next
          found++; dev=$3
          if($4!="/" || $(NF-3)!="-" || $(NF-2)!="tmpfs" || $(NF-1)!="p1-s36-cow" ||
             !flags($6,1) || !flags($NF,0) || dev !~ /^0:[1-9][0-9]*$/) bad=1
          # Linux stat st_dev encodes minor bits 8..19 at bits 20..31.
          m=substr(dev,3)+0
          if(m>1048575 || id[1]+0 != (m%256)+int(m/256)*1048576) bad=1
      }
      END { exit(bad || found!=1 || mounts[dev]!=1) }
    ' /proc/self/mountinfo || exit 1
    # Keep a sentinel so command substitution cannot hide newline-only names.
    entries=$("$B" ls -A "$COW_MOUNT" && printf .) && [ "$entries" = . ] || exit 1
    now=$("$B" stat -f -c "$fmt" "$COW_MOUNT") && [ "$now" = "$space" ] || exit 1
    again=$("$B" stat -c '%d:%i:%u:%a' "$COW_MOUNT") && [ "$again" = "$identity" ] || exit 1
    [ ! -L "$COW_MOUNT" ] && [ ! -e "$COW" ] && [ ! -L "$COW" ]
)
