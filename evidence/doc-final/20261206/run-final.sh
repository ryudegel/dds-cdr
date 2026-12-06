#!/bin/bash
set -u
cd "$(dirname "$0")/.."
for k in release san portable; do
 ( if [[ $k == portable ]]; then bash evidence/run-portable.sh; else bash evidence/run-full.sh "$k"; fi >"evidence/$k.log" 2>&1; echo $? >"evidence/$k-exit.txt" ) &
done
wait
