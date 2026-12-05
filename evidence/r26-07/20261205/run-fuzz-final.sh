#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
python candidate/tests/fuzz/make_seeds.py seeds-final
mkdir -p corpus-final
cp -a seeds-final/. corpus-final/
ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./fuzz-cdr corpus-final -runs=500000 -seed=20261208 -max_len=4098 -len_control=0 -artifact_prefix=evidence/ > evidence/fuzz-final.log 2>&1
