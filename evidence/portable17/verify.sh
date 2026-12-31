#!/usr/bin/env bash
# Compare executable sections only for the two portable builds, whose internal symbol names differ.
set -euo pipefail
cmp pbase/CdrBuffer.o pauto/CdrBuffer.o
cmp pbase/ValueCodec.o pauto/ValueCodec.o
for name in plain portable; do
    objdump -h "p$name/ValueCodec.o" | awk '/CODE/{print prev}{prev=$2}' > "$name.sections"
    : > "$name.code"
    while read -r sec; do
        objcopy --only-section="$sec" -O binary "p$name/ValueCodec.o" part.bin
        cat part.bin >> "$name.code"
    done < "$name.sections"
    test -s "$name.code"
    wc -c "$name.code"
    sha256sum "$name.code"
done
cmp plain.code portable.code
