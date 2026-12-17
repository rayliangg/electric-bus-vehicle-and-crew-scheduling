#!/bin/bash
# Download and build the HiGHS 1.6.0 static library into highs_native/
set -e
set -o pipefail
cd "$(dirname "$0")"
OUT=$PWD/highs_native
CMAKE=${CMAKE:-$PWD/venv/bin/cmake}
URL=https://github.com/ERGO-Code/HiGHS/archive/refs/tags/v1.6.0.tar.gz
SHA=71962981566477c72c51b8b722c5df053d857b05b4f0e6869f455f657b3aa193
mkdir -p "$OUT/download"
TAR=$OUT/download/highs-1.6.0.tar.gz
[ -f "$TAR" ] || curl -sSL -o "$TAR" "$URL"
echo "$SHA  $TAR" | sha256sum -c -
rm -rf "$OUT/source" "$OUT/build" "$OUT/lib" "$OUT/include"
mkdir -p "$OUT/source"
tar xzf "$TAR" -C "$OUT/source" --strip-components 1
"$CMAKE" -S "$OUT/source" -B "$OUT/build" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-ffp-contract=off -DCMAKE_CXX_FLAGS=-ffp-contract=off \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DZLIB=OFF > "$OUT/cmake.log"
"$CMAKE" --build "$OUT/build" --target highs -j 6 >> "$OUT/cmake.log"
mkdir -p "$OUT/lib" "$OUT/include"
cp "$OUT/build/lib/libhighs.a" "$OUT/lib/"
cp "$OUT/build/HConfig.h" "$OUT/include/"
cp -R "$OUT/source/src/." "$OUT/include/"
echo "== done: $OUT/lib/libhighs.a"
