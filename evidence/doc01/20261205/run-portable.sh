#!/usr/bin/env bash
set -euxo pipefail
cd "$(dirname "$0")/.."
cmake -G Ninja -S candidate -B build-portable -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-U__SSE2__
cmake --build build-portable --parallel 2
ctest --test-dir build-portable --no-tests=error --output-on-failure --output-junit "$(pwd)/evidence/portable.xml"
