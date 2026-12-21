#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PYTHONDONTWRITEBYTECODE=1
unset P1_ROOT G01_SAMPLE
EXO=$(cd ../../../.. && pwd)
if [ ! -f "$EXO/tools/p1/native-virgl-presenter.c" ]; then EXO=$(cd ../../../../exoboot && pwd); fi
SKR=${SKRILLEX_ROOT:?absolute path to Skrillex source required}
: "${P1_XFONT:?path to original libXfont2 required}"
: "${G09_ANALYZER:?path to prepared G09 panel_geometry.py required}"
scratch=$(mktemp -d "${TMPDIR:-/tmp}/g09-coordinates.XXXXXXXX")
trap 'rm -f -- "$scratch/check.c" "$scratch/check.so"; rmdir -- "$scratch"' EXIT
python3 -B source_check.py "$EXO" "$SKR" > "$scratch/check.c"
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -shared -fPIC \
    -I"$EXO/tools/p1" -I"$SKR/tools/virgl" -I"$SKR/include" \
    "$scratch/check.c" "$EXO/tools/p1/native-presenter-geometry.c" -lm -o "$scratch/check.so"
CHECK_SO="$scratch/check.so" python3 -B -m unittest -v test_coordinates
