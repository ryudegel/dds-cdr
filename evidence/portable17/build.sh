#!/usr/bin/env bash
# Run from a checkout or supply source and build directories.
set -euo pipefail
src=$1
out=$2
mode=$3
mkdir -p "$out"
flags=(-std=c++17 -pedantic-errors -Wall -Wextra -Werror -I"$src/include")
case "$mode" in
    portable|san-portable) flags+=(-DDDS_CDR_PORTABLE_ONLY=1) ;;
    auto|san-auto) ;;
    *) exit 2 ;;
esac
case "$mode" in
    san-*) flags+=(-O1 -g1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie) ;;
    *) flags+=(-O3 -DNDEBUG) ;;
esac
echo "$src $mode ${flags[*]}"
g++ --version | head -1
compile(){
    local file=$1 name
    name=$(basename "$file" .cpp)
    if [[ $file == "$src/src/"* ]]; then
        g++ "${flags[@]}" -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -c "$file" -o "$out/$name.o"
    else
        g++ "${flags[@]}" "$file" "$out"/*.o -o "$out/$name"
    fi
    echo "built $name"
}
parallel_build(){
    local i=0 pid
    local pids=()
    for f in "$@"; do
        compile "$f" & pids+=($!)
        if (( ++i % ${JOBS:-5} == 0 )); then
            for pid in "${pids[@]}"; do wait "$pid"; done
            pids=()
        fi
    done
    for pid in "${pids[@]}"; do wait "$pid"; done
}
parallel_build "$src"/src/*.cpp
if [[ $mode == san-* ]]; then
    parallel_build "$src"/tests/test_{buffer,unicode,utf8_scalar,utf16_scalar,value,bulk_append,fuzz,large_payload}.cpp
else
    parallel_build "$src"/tests/*.cpp
fi
