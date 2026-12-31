#!/usr/bin/env bash
set -eu
out=$1
export ASAN_OPTIONS=detect_leaks=0
count=0
for t in "$out"/test_* "$out"/bench_{transaction,storage,bulk,mutable_union}; do
    [[ -x "$t" ]] || continue
    echo "RUN ${t##*/}"
    "$t"
    count=$((count+1))
done
case "${out##*/}" in
    psan-*) test "$count" = 8 ;;
    *) test "$count" = 40 ;;
esac
echo "PASS $count"
