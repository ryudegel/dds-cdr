#!/usr/bin/env bash
set -euo pipefail
scripts=$(cd "$(dirname "$0")";pwd)
g++ -O3 -std=c++17 -pedantic-errors -Wall -Wextra -Werror -fPIC -Icore/include -c "$scripts"/{array,string}.cpp
for mode in base auto plain portable; do
    g++ -shared array.o string.o "p$mode"/*.o -o "$mode.so"
done
cp base.so control.so
cmp base.so auto.so
sha256sum base.so auto.so control.so portable.so plain.so
taskset -c "${CPU:-3}" python3 "$scripts/compare.py"
