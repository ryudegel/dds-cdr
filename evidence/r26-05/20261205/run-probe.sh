#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for rev in base candidate;do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/alloc-probe.cpp "$rev"/src/*.cpp -o "alloc-$rev"
 "./alloc-$rev" > "evidence/alloc-$rev.csv"
done
