#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for rev in base swar chunk; do
 clang++ -std=c++17 -O2 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Werror -I"$rev/include" candidate/tests/test_bulk_append.cpp "$rev"/src/*.cpp -o "focused-$rev"
 ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "./focused-$rev"
done
