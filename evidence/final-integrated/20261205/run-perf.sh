#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
CANDIDATE="$(pwd)/candidate" bash evidence/run.sh
python evidence/analyze.py > evidence/analysis.log
base=$(echo base/*)
for rev in old new; do
 root=$base; flags=(); if [[ $rev == new ]];then root=candidate;flags=(-DNEW_ENGINE);fi
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror "${flags[@]}" -I"$root/include" evidence/probe-policy.cpp "$root"/src/*.cpp -o "probe-$rev"
 "./probe-$rev" > "evidence/policy-$rev.log"
done
