#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for rev in base swar chunk; do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/bench.cpp "$rev"/src/*.cpp -o "bench-$rev" &
done
wait
for r in {1..7}; do
 case $((r%3)) in 1) order=(base swar chunk);;2) order=(chunk base swar);;0) order=(swar chunk base);;esac
 for rev in "${order[@]}"; do taskset -c 0 "./bench-$rev" > "evidence/$rev-$r.csv"; done
done
