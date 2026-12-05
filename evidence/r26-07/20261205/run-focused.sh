#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
clang++ -std=c++17 -O2 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Werror -Icandidate/include candidate/tests/test_allocation_rollback.cpp candidate/src/*.cpp -o focused
ASAN_OPTIONS=halt_on_error=1:detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ./focused
