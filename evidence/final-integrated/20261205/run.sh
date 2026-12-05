#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
base=$(echo base/*)
candidate=${CANDIDATE:-/mnt/data/cdr-memory/candidate}
g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$base/include" evidence/bench-final.cpp "$base"/src/*.cpp -o bench-old
g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -DNEW_ENGINE -I"$candidate/include" evidence/bench-final.cpp "$candidate"/src/*.cpp -o bench-new
for r in $(seq 1 7); do
 if ((r%2)); then order=(0 1 2 3 4); else order=(4 3 2 1 0); fi
 for p in "${order[@]}"; do
   bin=bench-new; if ((p==0)); then bin=bench-old; fi
   taskset -c 0 "./$bin" "$p" > "evidence/p$p-r$r.csv"
 done
done
