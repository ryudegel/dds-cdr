#!/bin/bash
set -euxo pipefail
cd "$(dirname "$0")/.."
for kind in release san; do
 if [[ $kind == release ]];then CXX=g++ bash evidence/run-abi.sh abi-old candidate evidence "abi-$kind"; else CXX=clang++ bash evidence/run-abi.sh abi-old candidate evidence "abi-$kind" -fsanitize=address,undefined -fno-omit-frame-pointer;fi >"evidence/abi-$kind.log" 2>&1
 for f in old-symbols new-symbols missing-demangled missing-nondetail;do cp "abi-$kind/$f.txt" "evidence/abi-$kind-$f.txt";done
 cp "abi-$kind/clients.sha256" "evidence/abi-$kind-clients.sha256"
done
for rev in abi-old candidate; do
 clang++ -std=c++17 -I"$rev/include" -Xclang -fdump-record-layouts -fsyntax-only evidence/layout.cpp > "evidence/layout-$rev.log" 2>&1
 done
cmake -S evidence/consumer -B build-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DCDR_SOURCE="$(pwd)/candidate"
cmake --build build-consumer --parallel 2
ctest --test-dir build-consumer --no-tests=error --output-on-failure
nm -D --defined-only build-consumer/libconsumer.so > evidence/consumer-exports.log
readelf -d build-consumer/libconsumer.so > evidence/consumer-needed.log
! grep -q 'dds.*cdr' evidence/consumer-exports.log
! grep -Ei 'NEEDED.*(dds|cdr)' evidence/consumer-needed.log
