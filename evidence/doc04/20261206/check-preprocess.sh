#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d);trap 'rm -rf "$work"' EXIT
for f in base/src/*.cpp; do
 name=${f##*/}
 (cd base; g++ -std=c++17 -DNDEBUG -Iinclude -E -P "src/$name") > "$work/old.i"
 (cd candidate; g++ -std=c++17 -DNDEBUG -Iinclude -E -P "src/$name") > "$work/new.i"
 cmp "$work/old.i" "$work/new.i"; echo "$name PASS"
done
