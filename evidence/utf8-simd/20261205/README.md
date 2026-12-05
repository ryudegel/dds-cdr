# Mixed UTF-8 SIMD optimization

Baseline e56942386a3d09dee8a74f33c40970134bc8950e; prior exact 70-file wire source restored and compared. Only two source/test files changed. Adopt v2 for local development, not final acceptance.

## Design
Prior implementation accelerated ASCII prefix, then validated all remainder scalar. New mixed SSE2 validator compares continuation masks to expected masks from lead bytes, carries up to three pending positions across block edges, rejects NUL/illegal lead bytes, and checks E0/ED/F0/F4 second-byte restrictions with an overlapping load guarded by remaining >=17. Scalar tail consumes pending continuation bytes before normal scalar processing. All ASCII prefix fast path kept in v2. Basic string handling and UTF-16 unchanged; non-SSE2 portable source path unchanged. No public API/ABI layout change or new dependencies.

## Correctness
Each v1 and v2: expanded independent code-point oracle, 4,930,632 conditions per build (four configurations, same inputs repeated; 19,722,528 per candidate). All scalars across SIMD boundary, all byte pairs at nine boundary positions, exact-sized unaligned buffers, random valid mixtures, mutations and truncation. SSE2 and forced portable (-U__SSE2__) with optimized and ASan/UBSan builds all passed. Portable source branch on x86 is not ARM64 execution. v2 actual full CMake Release 38/38 (15.35s), RelWithDebInfo ASan/UBSan 38/38 (40.15s), both JUnit counts confirmed zero failure/skip/disabled. GCC14.2 and Clang17, Linux x86_64. Original logs ctest-oracle-originals.tar.gz. v1 not full-regression tested.

## Performance
Both candidate revisions compared separately against same baseline: 7 alternating paired rounds x 384 conditions x 2 binaries = 5,376 batches each; 10,752 total. CPU affinity 0, GCC -O3 -DNDEBUG. 128B/64KiB/1MiB/10MiB, XCDR1/2, LE/BE, Basic/Strict, four fixtures: 0 ASCII, 1 Korean, 2 alternating Korean/English, 3 mixed sentence. Modes 0 write, 1 fresh read, 2 reused destination read. Actual ValueCodec API, independent golden frame and roundtrip checks. Both sides same unlimited benchmark decode budgets, not default-budget product benchmark. Ratios calculated per condition from median of seven, then median/min/max for group. large-summary.csv is a DERIVED summary, not raw data. >=64KiB:
- v1 ASCII Strict 1.348340 / 1.310453 / 1.312625 -> rejected.
- v2 ASCII Strict 1.025155 / .991021 / .996289.
- v2 Korean Strict .455355 / .458752 / .458857.
- v2 alternating Strict .394418 / .425663 / .428571.
- v2 mixed sentence Strict .323493 / .281064 / .281678.
- v2 Basic overall large median .997754; max 1.265081, ASCII Strict write max 1.203062. Do not claim all individual conditions improve. Synthetic measured data only, no allocation count or actual UMAA/product timing.

## Reproduction
From repo root, extract exact baseline to base/ and current source to candidate/ (standalone source dirs). For v1 use rejected-v1.h instead of candidate/include/dds/cdr/detail/UnicodeValidation.h and restore v2 after its run. Oracle:
```bash
for variant in sse2 portable; do
 flags=(); if [ "$variant" = portable ]; then flags=(-U__SSE2__); fi
 for san in release sanitizer; do
  opts=(-O3 -DNDEBUG); if [ "$san" = sanitizer ]; then opts=(-O1 -g -DNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer); fi
  clang++ -std=c++17 -Wall -Wextra -Werror "${opts[@]}" "${flags[@]}" -Icandidate/include candidate/tests/test_utf8_scalar.cpp -o /tmp/cdr-utf8-test
  ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 /tmp/cdr-utf8-test
 done
done
```
Benchmark:
```bash
for rev in base candidate; do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -I"$rev/include" evidence/utf8-simd/20261205/bench-utf8.cpp "$rev"/src/*.cpp -o "bench-$rev"
done
for round in $(seq 1 7); do
 order=(base candidate); if ((round%2==0)); then order=(candidate base); fi
 for rev in "${order[@]}"; do taskset -c 0 "./bench-$rev" > "$rev-$round.csv"; done
done
```
Full CTest: standard CMake Release and RelWithDebInfo Clang flags -fsanitize=address,undefined -fno-omit-frame-pointer; DDS_CDR_BUILD_TESTS=ON; ctest --no-tests=error --output-on-failure --output-junit results.xml. Full exact scripts and original logs included in backup.

## Evidence / archive
- Current header SHA256 fd77f8fe4ec16ee00020e3d55d13a4c10d94e370beba44aa9a2a297998961e42, Git blob f569c3b7932ca07d8fc91f7f501fc35ff468a4c3.
- Extended test SHA256 696b578a3bbd0f7c6dad6a5db0a92e75040ef8ac8292b732e6097c35ba6217a1, Git blob 61cb36a3c3d06f3893a6370feba354d1aa80ec88.
- rejected-v1.h SHA256 86e12b1823a78babd4a804a2b63c3f4811f82b38e7e87838372aae5d2581d375, blob 0c38ca44be380f4610dec17232543299a7e45960. Original rejected.patch SHA256 c87f0ca1f6c6dec8d969da38ed6ad8c0992790b831130238c24fb50443f250eb retained in backup.
- bench-utf8.cpp SHA256 a7d9b7f345265545b8aa011b876731d6601379ff5eae6ef25e30055903ace0ba, blob 8093bda9129e780b5751b1bf439c7c0dc99a3f9f.
- ctest-oracle-originals.tar.gz SHA256 ff0f0e175399b31c958350d09e39785b1c640fb6fc5f6a349c54c668aedbefe2, blob 0a9a58354c3b6eadfc6fb591e48c8ec9a136e28c.
- Full private backup dds-cdr-utf8-simd-validation.zip SHA256 4492ca17b261c15670e62fd4e1ac89e25f485756f09909d5897ada325153c6f4 (132 files): candidate source, original 28 CSVs, v1 and v2 oracle/bench logs, build/JUnit/CTest logs, repro scripts, source blob manifests, rejected diff, all per-file SHA256. Raw timing CSVs and remaining raw logs not fully uploaded to GitHub: connector supports text/base64 blobs but no direct container ZIP transfer, retain pending archive and user attachment. Previous historical evidence also pending. Do not claim remote full archival.

No Actions. NEXT allocation/lifetime/rollback audit, initial baseline comparison, platform/vendor/fuzz/review. No final release.
