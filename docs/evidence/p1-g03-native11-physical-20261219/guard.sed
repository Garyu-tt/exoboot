135s/^/N="\n";L=$($B --list)||L=;/;136s@^.*||@case $N$L$N in *$N$applet$N*)continue;;esac;@;144s@.*@c=;IFS= read -r -d "" c 2>/dev/null <"$process/comm"||[ "$c" ]||continue;comm=${c%"${c##*[!$N]}"}@
