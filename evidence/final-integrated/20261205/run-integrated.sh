#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for kind in release san portable; do
 if [[ $kind == portable ]]; then bash evidence/run-portable.sh; else bash evidence/run-full.sh "$kind"; fi > "evidence/$kind.log" 2>&1
done
clang++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer -Icandidate/include candidate/tests/fuzz/fuzz_cdr.cpp candidate/src/*.cpp -o fuzz-cdr
python candidate/tests/fuzz/make_seeds.py seeds
for seed in 20261210 20261211; do
 mkdir "corpus-$seed"; cp -a seeds/. "corpus-$seed/"
 ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./fuzz-cdr "corpus-$seed" -runs=1000000 -seed="$seed" -max_len=4098 -len_control=0 -artifact_prefix=evidence/ > "evidence/fuzz-$seed.log" 2>&1
done
