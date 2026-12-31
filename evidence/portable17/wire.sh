#!/usr/bin/env bash
set -euo pipefail
scripts=$(cd "$(dirname "$0")";pwd)
flags=(-O3 -std=c++17 -Wall -Wextra -Werror -pedantic-errors)
for mode in base auto portable; do
    opts=(-Icore/include)
    if [[ $mode == base ]]; then opts=(-Icdr_base/include); fi
    if [[ $mode == portable ]]; then opts+=(-DDDS_CDR_PORTABLE_ONLY=1); fi
    g++ "${flags[@]}" "${opts[@]}" "$scripts/wire.cpp" "p$mode"/*.o -o "wire-$mode"
    "./wire-$mode" write "$mode.bin"
    cmp base.bin "$mode.bin"
    sha256sum "$mode.bin"
done
for a in base auto portable; do
    for b in base auto portable; do
        "./wire-$b" read "$a.bin"
        echo "$a to $b PASS"
    done
done
for mode in auto portable; do
    opts=(-Icore/include)
    if [[ $mode == portable ]]; then opts+=(-DDDS_CDR_PORTABLE_ONLY=1); fi
    for obj in CdrBuffer ValueCodec; do
        g++ "${flags[@]}" "${opts[@]}" -DNDEBUG -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -c "core/src/$obj.cpp" -o checked.o
        cmp checked.o "p$mode/$obj.o"
        sha256sum "p$mode/$obj.o"
    done
done
for mode in base auto; do (cd "p$mode"; sha256sum *.o) > "p$mode.objects"; done
diff pbase.objects pauto.objects
cat pauto.objects
g++ "${flags[@]}" -Icore/include -DDDS_CDR_PORTABLE_ONLY=1 -M core/src/*.cpp > portable.d
if grep -Ei 'intrin\.h|UnicodeSse2.h' portable.d; then exit 1; fi
grep -o '.*UnicodePortable.h' portable.d
g++ "${flags[@]}" -Icore/include -mno-sse2 -fsyntax-only core/src/*.cpp
echo "No SSE2 target PASS"
