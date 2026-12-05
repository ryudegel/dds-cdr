#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
clang++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer -Icandidate/include candidate/tests/fuzz/fuzz_cdr.cpp candidate/src/*.cpp -o fuzz-cdr
python candidate/tests/fuzz/make_seeds.py seeds
for seed in 20261205 20261206 20261207; do
 mkdir -p "corpus-$seed"; cp -a seeds/. "corpus-$seed/"
 ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./fuzz-cdr "corpus-$seed" -runs=200000 -seed="$seed" -max_len=4098 -artifact_prefix="evidence/" > "evidence/fuzz-$seed.log" 2>&1
done
