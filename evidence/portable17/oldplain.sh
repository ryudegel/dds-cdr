#!/usr/bin/env bash
# Exercise the old non-SSE2, non-builtin code without changing system headers.
set -euo pipefail
mkdir -p oldplain/dds/cdr/detail pplain
sed 's/^#if defined(__SSE2__).*/#if 0/' cdr_base/include/dds/cdr/detail/UnicodeValidation.h > oldplain/dds/cdr/detail/UnicodeValidation.h
sed -e 's/^#if defined(_MSC_VER).*/#if 0/' -e 's/^#elif defined(__GNUC__).*/#elif 0/' cdr_base/src/CdrBuffer.cpp > oldplain/CdrBuffer.cpp
cp pbase/*.o pplain/
flags=(-std=c++17 -pedantic-errors -O3 -DNDEBUG -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Ioldplain -Icdr_base/include)
g++ "${flags[@]}" -c cdr_base/src/ValueCodec.cpp -o pplain/ValueCodec.o
g++ "${flags[@]}" -c oldplain/CdrBuffer.cpp -o pplain/CdrBuffer.o
cmp pplain/CdrBuffer.o pportable/CdrBuffer.o
