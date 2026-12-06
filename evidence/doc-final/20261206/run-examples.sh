#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
mkdir -p examples-bin
for kind in release san portable; do
 cxx=g++; flags=(-std=c++17 -O2 -Wall -Wextra -Werror)
 if [[ $kind == san ]]; then cxx=clang++;flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer); elif [[ $kind == portable ]];then cxx=clang++;flags+=(-U__SSE2__);fi
 for f in candidate/docs/manual/examples/*.cpp;do
  name=${f##*/};name=${name%.cpp}
  "$cxx" "${flags[@]}" -Icandidate/include "$f" build-$kind/CMakeFiles/dds_cdr.dir/src/*.o -o "examples-bin/$name-$kind"
  ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "examples-bin/$name-$kind"
 done
done
