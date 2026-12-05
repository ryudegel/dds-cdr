# Full Wire SIMD candidate validation

## Exact source
- Remote checkpoint: edc986eb1f79d41f2d277d3c2af8593f95143d2e, source checkpoint d12a164d0ad166a20fb48860c6873de13b27e5fe. All 70 standalone source/build/test/fuzz blobs verified against remote tree, no local source modifications. User backup SHA256 6677f4f4e48f26b658091602844512a4b73832e258ac373abe03b518959b2347; all 17 nested archives validated.
- Comparison baseline: dds-cdr-sse2-integrated-candidate.zip SHA256 4d51e318b81fc3cabf4afae577067efa10eba21ef17dc326d074fadf972ed06e. Only UnicodeValidation.h differs between the two 70-file local source trees. Parent header blob 8b6447496029d58275fc035fda81900f01ad4739; current header 4bb5f01debead1074aa3afa1aecdfa215d0f8b4f. This is the immediate experimental parent, not necessarily the Git commit parent.

## Regression
Linux x86_64, AMD EPYC 9V74, GCC14.2 Release, Clang17 RelWithDebInfo, CMake3.31.6, Ninja. Original CMake configuration, DDS_CDR_BUILD_TESTS=ON. All 38 registered and executed in each build, zero failures, disabled or skipped (JUnit inspected). Explicit std::abort/failure checks, no assert calls in standalone tests; NDEBUG does not disable checks. ASan and UBSan halt_on_error=1, leak detection enabled. Both builds completed and CTest exit 0. Release 18.10s, sanitizer 36.79s; these CTest wall-clock timings are not a matched performance comparison. Prior focused UTF16 oracle evidence remains applicable.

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

## Matched ValueCodec benchmark
Actual C++ public API, fresh output write, fresh destination read, reused destination read. Korean/English alternating BMP units, 128 B, 64/128 KiB, 1/10 MiB. Both versions/orders/policies. All 120 cases per binary per round checked against independently generated golden bytes and roundtrip; 7 alternating paired rounds, 1680 measured batches. Both use unlimited decode work/byte budget because repeated seek does not replenish per-sample counters. First attempt with default budget aborted; likely cumulative-budget exhaustion (no exact failure-line instrumentation); corrected benchmark-only setting, production defaults unchanged. Timings measured after CTest finished, one CPU (taskset -c 0), no overlapping benchmark processes.

Per-condition median of seven timings, then median/min/max of candidate/parent ratios. >=64KiB:
| Policy | Write | Fresh read | Reused read |
|---|---:|---:|---:|
| Basic | .999375 | 1.001697 | 1.001772 |
| Strict | .986179 | .997653 | .183471 |

Strict reused read all 16 large-size conditions .155450–.236834, 5.45x median speedup; at 1MiB XCDR1 LE 320247ns -> 62571.4ns, BE 380767ns -> 64665.8ns. Basic large cases worst ratios 1.140511/1.173869/1.145042; Strict unaffected paths 1.127947/1.044956 worst; do not claim no regression on every condition. These are synthetic runner-specific measurements, not product or tail latency. No allocations measured. Adopt local candidate only.

```bash
# parent and wire are exact source roots, each containing include/ and src/.
for rev in parent wire; do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/wire-simd/20261205-full/bench-wire.cpp "$rev"/src/*.cpp -o "bench-$rev"
done
for round in $(seq 1 7); do
 order=(parent wire)
 if ((round % 2 == 0)); then order=(wire parent); fi
 for rev in "${order[@]}"; do
   taskset -c 0 "./bench-$rev" > "bench-$rev-$round.csv"
 done
done
```

## Evidence
- ctest-originals.tar.gz: original Release and sanitizer CTest stdout logs, SHA256 865efe6934527db98e7223f797eea3f46cc5eb6c89cb5fd0d4ec4ac0c9e7ae41, Git blob 4474d76ea7bbcd3c7e23bd025fbc315aaae05e36.
- benchmark-originals.tar.gz: all 14 original CSVs, SHA256 cab4191124b810456668bd368c1e7e21780b740b8e9fd6d98e77fa717d12de18, Git blob 32135483243743c034dd64b195fa21b56bbf0e9f.
- bench-wire.cpp: exact successful benchmark source, SHA256 1aae3d20ef220ebfb26a5b6a0afce5ae47cf86ccf9835b1eb2cc7fed4af862ff, Git blob c7bff4f4999566721fce597f554979e2e24c6a9f.
- Full private attachment dds-cdr-wire-full-validation.zip SHA256 93613567bc7b5787131f6f7b04b42c363d45eb8afea819d064cdf69d142a1d07: remaining raw build, config, JUnit, full CTest LastTest stdout, original scripts, failed benchmark attempt source/log, source blob list, archive check, original CSV and aggregated CSV, SHA256 manifest. Not fully uploaded to GitHub in this checkpoint; remaining remote archival pending, as are previously recovered historical original reports/CSV/patch ZIPs. Git connector supports text/base64 blobs but no direct container ZIP upload; partial transfer by manually encoded verified blobs. Do not claim full archival.
- No production edits, no Actions. Next HANDOVER item 4, remaining archive, baseline and platform/vendor/product/review tests.
