#!/bin/bash
# Build bin/evsp_highs (CPLEX replaced by HiGHS, see highs_shim/). Run environment/setup.sh first.
set -e
set -o pipefail
cd "$(dirname "$0")"
H=$(cd .. && pwd)/environment/highs_native
if [ ! -f "$H/lib/libhighs.a" ]; then echo "$H/lib/libhighs.a not found, run ../environment/setup.sh first"; exit 1; fi
export CXX=g++
export FLAGS="-O3 -ffp-contract=off -w -DNDEBUG -I./highs_shim -I$H/include -I./include"
echo "== compiler: $($CXX --version | head -1)"
rm -rf build
mkdir -p build bin
compile() {
  local language="-x c++ -std=c++17"
  case $1 in *.c) language="-x c -std=c99";; esac
  $CXX $language $FLAGS -c "$1" -o "build/$(echo "$1" | tr / _).o"
}
export -f compile
{ ls source/*.cpp; find latticeRCSP/latticeRCSP latticeRCSP/mrcsp -name '*.cpp' -o -name '*.c'; find include -name '*.cc'; } |
  xargs -P 6 -n 1 bash -c 'compile "$0"'
$CXX -O3 -o bin/evsp_highs build/*.o "$H/lib/libhighs.a" -pthread
echo "== shared libraries"
ldd bin/evsp_highs
echo "== done: bin/evsp_highs"
