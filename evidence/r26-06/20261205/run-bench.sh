#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for rev in base candidate; do
 g++ -std=c++17 -O3 -DNDEBUG -U__SSE2__ -Wall -Wextra -Werror -I"$rev/include" evidence/bench.cpp "$rev"/src/*.cpp -o "bench-$rev"
done
for r in {1..7}; do
 if ((r%2));then order=(base candidate);else order=(candidate base);fi
 for rev in "${order[@]}";do taskset -c 0 "./bench-$rev" > "evidence/$rev-$r.csv";done
done
