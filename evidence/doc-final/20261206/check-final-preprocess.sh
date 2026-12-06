#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d);trap 'rm -rf "$work"' EXIT
for mode in gcc clang portable; do
 flags=(-std=c++17 -DNDEBUG -Iinclude -E -P);cxx=clang++
 if [[ $mode == gcc ]];then cxx=g++;elif [[ $mode == portable ]];then flags+=(-U__SSE2__);fi
 for f in reviewed/src/*.cpp; do
  name=${f##*/}
  (cd reviewed; "$cxx" "${flags[@]}" "src/$name") > "$work/old.i"
  (cd candidate; "$cxx" "${flags[@]}" "src/$name") > "$work/new.i"
  cmp "$work/old.i" "$work/new.i"; echo "$mode $name PASS"
 done
done
