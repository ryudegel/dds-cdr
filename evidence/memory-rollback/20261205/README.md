# Allocation / lifetime and rollback checkpoint

Baseline 33e573c3c3aadec088bcdce8c79fa2ab95bc9efd, previous 70-file standalone candidate; new candidate has 71 files. Changed two production translation units, CMake registration and new standalone test. No public signature, wire format or class layout change. Wide input is validated before growth allocation; fresh UTF16 output still constructs live char16_t objects using C++17 string construction before byte copy. Self-append checks live source range, remembers offset, resizes the vector, then copies from the relocated live source. No writes into unconstructed capacity, no stale source pointers. Existing non-overlap path unchanged.

## Allocation repro (before/after)
Ordinary global new/new[] calls counted only during API calls on Linux x86_64. Invalid leading UTF16 BOM, XCDR2 LE Strict, 65536 units: 1->0. Self append 65536 bytes: growth 2->1, reserved 1->0. Reproducer source and original stdout included. No claim about aligned/custom allocator or other STL implementations.

## Regression
GCC14.2 Release: 39/39, 16.89s. Clang17 RelWithDebInfo ASan+UBSan: 39/39, 39.83s. Both actual full CTest runs, JUnit zero failures/skips/disabled, ASan/UBSan halt_on_error enabled. New test each build: 84 injected allocation failures and 84 no-allocation checks; same fixture matrix repeated. Fresh write exceptions preserve prefix/cursor; retry after read exception without rebind proves budget restoration; reusable outputs and self-subrange append tested; fifth limit push alloc failure rolls back outer read transaction. Malformed UTF16 rejected before allocation even if capacity insufficient. This does not establish arbitrary user callback output rollback or generic ownership/guard misuse safety. Full core lifecycle audit remains limited to inspected paths and existing guard contracts.

```bash
cmake -G Ninja -S . -B build-release -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build-release --parallel 4
ctest --test-dir build-release -N
ctest --test-dir build-release --no-tests=error --output-on-failure --output-junit "$PWD/release-results.xml"
export ASAN_OPTIONS=halt_on_error=1:detect_leaks=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
cmake -G Ninja -S . -B build-san -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-san --parallel 4
ctest --test-dir build-san -N
ctest --test-dir build-san --no-tests=error --output-on-failure --output-junit "$PWD/san-results.xml"
```

## Matched benchmark
128 conditions per revision, 7 alternating paired rounds, 1792 batches. GCC -O3 -DNDEBUG, pinned CPU 0, after CTest completion. 128B/64KiB/1MiB/10MiB, XCDR1/2, LE/BE, Basic/Strict. Wire constructed independently and decoded output checked; self-append expected byte vector checked. Each API call timed individually (clock overhead affects short times); setup, sample rebind, capacity preparation, result checking not timed. Default budget, reset by fresh bind, not repeated seek with unlimited budget. Modes 0 valid fresh UTF16 read, 1 invalid leading BOM fresh read, 2 self-append growth, 3 reserved self-append. Each condition median of 7 timings, ratios grouped by policy/mode. >=64KiB:
| Policy | Valid fresh read | Invalid leading BOM | Self-append growth | Self-append reserved |
|---|---:|---:|---:|---:|
| Basic | 1.031182 | .001379 | .668215 | .715232 |
| Strict | .991128 | .001340 | .685030 | .718479 |

Valid fresh Basic max 1.340944, Strict max 1.143024. Growth and reserved improvements observed in every measured condition overall, not product-level guarantees. Adopt both changes for lower allocation count and rejecting invalid input before allocation; normal valid-path latency tradeoff retained for follow-up. No guarantee for late malformed character, arbitrary workload, or all platforms. No independent review yet.

```bash
# base and candidate exact source roots, current repo evidence source paths
for rev in base candidate; do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/memory-rollback/20261205/bench-memory.cpp "$rev"/src/*.cpp -o "bench-$rev"
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/memory-rollback/20261205/repro-baseline.cpp "$rev"/src/*.cpp -o "repro-$rev"
 "./repro-$rev" > "repro-$rev.log"
done
for round in $(seq 1 7); do
 order=(base candidate); if ((round%2==0)); then order=(candidate base); fi
 for rev in "${order[@]}"; do taskset -c 0 "./bench-$rev" > "$rev-$round.csv"; done
done
```

## Evidence identity and retention
- src/CdrBuffer.cpp: blob 5c247d3a50543d8f94c80f9613ff4eb0ac126ea4, SHA256 4ab079b4993e64dd628905f901d8b9fc5a96fbe58ed958ffea6ac76b3fde07b5
- src/ValueCodec.cpp: blob ca93009054f2d1c94ddb86041bf45d4fb014fbf6, SHA256 4802850106c7650d5f527323487916bbb9e0d1c068fdd127384e607e599ddf2d
- CMakeLists.txt: blob e75d7222b62196c5ac6ce50bbf61b53071209df1, SHA256 5c76be9db227af849c5ca6abac3c9a1b43a6c6d0d663f6115bded50c2d14296b
- tests/test_allocation_rollback.cpp: blob 29a8da214868a154c6ce4582e981f94e8f869a94, SHA256 6d50a5816222f29b60594c5fd7d5d7ffe490a62dd4568e55d3837e160a269b4f
- bench-memory.cpp: blob bdfd3ef9a3db85a538e00b07dcae432027f95ec5, SHA256 639296f81d3b604ef6564d25e7c3c91ffdfb099756dbc5d320da47819bd79d10
- repro-baseline.cpp: blob 77bddc09f5f57d0060540a3440e231a83c9cf821, SHA256 91303b1e345af35770f7281a86104a5476822fdc1b396f6a985644e3753e860c
- ctest-originals.tar.gz: original Release/sanitizer CTest stdout, focused and allocation repro logs, blob 95421243e17c9f61f2032ff37f45bb70c6333b3f, SHA256 b11ac130594ca499c72cf5081148bd68c8eb380819fa998233f25ff0ea198cc9
- benchmark-originals.tar.xz: all 14 raw timing CSVs, blob 1e4eb56c1374e046124e58d1675f06c62a3cfabe, SHA256 7f96cac8de01c86b59077e79bd54aad521b71265ef0ed78bff688953c20bba3c
- Private conversation attachment dds-cdr-memory-rollback-validation.zip: 114 files, SHA256 f67084f3b228a6f07bada737f8e8f2492687f837d797952ff58e9134c67d1a8a, 189615 bytes; exact standalone candidate source, raw CSV, complete CTest/build/config/JUnit/driver logs, scripts, per-file SHA256 manifest, compressed evidence. Remaining original logs and full ZIP not yet transferred to GitHub, historical archival pending. Connector has no direct container-file binary upload; current two compressed raw evidence blobs transferred and hashes checked.
No Actions or external disclosure. Next matched original ba20a73 performance and remaining environment/review gates.
