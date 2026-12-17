#!/bin/sh
set -eu
project_dir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
: "${EXO_DEPS:?Set EXO_DEPS to the isolated dependency directory}"
python3 "$project_dir/scripts/review_gate.py" --check
export EXO_TOOLCHAIN="$EXO_DEPS/llvm-mingw-20261117-ucrt-ubuntu-22.04-x86_64"
export SOURCE_DATE_EPOCH=1797120000
export LC_ALL=C.UTF-8
cmake_path="$EXO_DEPS/cmake-3.31.12-linux-x86_64/bin/cmake"
"$cmake_path" -S "$project_dir" -B "$project_dir/build-windows-x64" -G Ninja \
  -DCMAKE_MAKE_PROGRAM="$EXO_DEPS/ninja/ninja" \
  -DCMAKE_TOOLCHAIN_FILE="$project_dir/cmake/windows-x64.cmake" \
  -DWEBVIEW2_SDK_DIR="$EXO_DEPS/webview2" -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCMAKE_CXX_FLAGS="-ffile-prefix-map=$project_dir=." \
  -DCMAKE_C_FLAGS="-ffile-prefix-map=$project_dir=."
"$cmake_path" --build "$project_dir/build-windows-x64" --parallel 2
"$EXO_TOOLCHAIN/bin/llvm-strip" "$project_dir/build-windows-x64/ExobootCompanion.exe"
mkdir -p "$project_dir/dist"
cp "$project_dir/build-windows-x64/ExobootCompanion.exe" "$project_dir/dist/ExobootCompanion.exe"
cp "$EXO_DEPS/webview2/LICENSE.txt" "$project_dir/dist/WebView2-LICENSE.txt"
mkdir -p "$project_dir/dist/licenses"
cp "$project_dir"/third_party/licenses/*.txt "$project_dir/dist/licenses/"
cp "$project_dir/LICENSE" "$project_dir/dist/licenses/ExobootCompanion-GPL-2.0.txt"
cp "$project_dir/third_party/puff/puff.h" "$project_dir/dist/licenses/puff-license-and-header.txt"
"$EXO_TOOLCHAIN/bin/llvm-readobj" --file-headers --coff-imports \
  "$project_dir/dist/ExobootCompanion.exe" > "$project_dir/dist/pe-inspection.txt"
(cd "$project_dir/dist" && sha256sum ExobootCompanion.exe > SHA256SUMS.txt)
