#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for mode in release san; do
 flags=(-O3 -DNDEBUG); if [[ $mode == san ]];then flags=(-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer);fi
 for test in utf8 utf16;do
 clang++ -std=c++17 -Wall -Wextra -Werror -U__SSE2__ "${flags[@]}" -Icandidate/include candidate/tests/test_${test}_scalar.cpp -o oracle-$test-$mode
 ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./oracle-$test-$mode
 done
done
