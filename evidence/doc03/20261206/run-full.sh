#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
kind=$1
if [[ $kind == release ]]; then
  cmake -G Ninja -S candidate -B build-release -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_COMPILER=g++
else
  cmake -G Ninja -S candidate -B build-san -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_COMPILER=clang++ '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined'
fi
cmake --build "build-$kind" --parallel 4
ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir "build-$kind" --no-tests=error --output-on-failure --output-junit "$(pwd)/evidence/$kind.xml"
