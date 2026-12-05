# Full local standalone regression — 2026-12-05

Validated source commit: 33f658e3892ad9ac4b41bbb9bae7f90ae461f3e2 (production core identical to fb36e7d). No production or test source changes in this evidence commit.

## Exact source and environment
Recovered prior private snapshots and applied exact source deltas from Git. Verified all 66 local files against current Git tree: 10 implementation, 12 headers, 32 standalone test sources, 11 benchmark sources and original CMakeLists.txt, no mismatches. This is the standalone core build, not all repo vendor/adapter harnesses. First attempted build contained stale copied core files; detected by manifest mismatch and replaced with exact fb36e7d backup before final build. No results from stale source counted.

Linux x86_64 little-endian, AMD EPYC 9V74 virtual CPU, 5 logical cores, GCC 14.2.0-19, CMake 3.31.6. Original CMake targets compiled using C++17, -Wall -Wextra -Werror, no diagnostics in final build logs. Release -O3 -DNDEBUG. Sanitized Debug -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie with -no-pie at executable link, ASAN_OPTIONS=detect_leaks=1:halt_on_error=1, UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1. Both CMake builds succeeded. Fast-CDR interop OFF, no Actions.

## Results
- Release CTest: 36/36, 0 failures, 0 skips, 7.86 s wall (4 parallel jobs); 32 functional tests + 4 registered benchmarks.
- ASan/UBSan CTest: 36/36, 0 failures, 0 skips, 60.97 s wall (4 parallel jobs), no reported sanitizer diagnostics. Fuzz included, not shortened. Initial tool invocation time-limited after 35 completed tests; standalone full fuzz exit 0 (52.38 s), then full CTest rerun completed exit 0, final fuzz 54.6024 s. First incomplete run not counted as complete.
- Fuzz: 4 version/endian combinations x (500,000 random + 10 x 25,000 seed mutations) = 3,000,000 legacy iterations, plus 99,503 reported nonempty new-member mutation cases (100,000 loop attempts). Both builds passed exact original test_fuzz.cpp, fixed seed. Not coverage-guided fuzz.
- 64 MiB primitive sequence payload (separate framing allowance), both versions/orders, reuse and truncated/budget rejection: passed both builds. Composite 8M-element sample remains a separate D-05 validation requirement.
- All 11 Release benchmark programs ran successfully: 10 original CMake targets (4 CTest, 6 standalone); bench_bytes.cpp was not registered in CMake and was compiled directly with same strict Release flags and exact CMake core objects. Attempt to invoke nonexistent CMake bench_bytes initially returned 127; direct build/run exit 0. This is execution/smoke evidence only, not an interleaved performance comparison to ba20a73/f3ab31e or DSS. No universal performance improvement claim.
- Per-test and benchmark exit/timing summaries in adjacent CSV files. Raw logs and JUnit XML in user conversation archive dds-cdr-33f658e-full-local-validation.zip, SHA256 fb929488a9f868f63761e3a789321b2b40482b03a73400679ef116ac02f44d6e. Exact source manifest in adjacent text file. Archive is private, no external upload. Raw file SHA256: manifest 941da3c423504722aa1fe39b9bad2667b30dafc34d921db4ca943d9044053c76; release.xml 498f9404d03c5a62910be6db17b427a217eb7372732c8ac8cc786451fad6d462; san.xml e591cf2ebf1db298c440da97cfc0e6292f59f83db05f39887dbd1ea9f71e1749; test-release.log 12a79114fdf675a569429c314727594f790bc1deae37765651d4320a1c9d3db9; test-san-final.log b186c90b2256c9400259a73d6c670153ecb8833168ec391db67fbcd2ac265c86; test-results.csv 799fdf4610bc60346d9ace6b270a96ee9fbf2c67a35434c5dd81b87e539f8f4d; bench-smoke-final.csv 9539e5e69459775a82f832dd49331e325d91b68451a8ea5a5e5424a637cf82d0.

## Reproduce (local, no Actions)
```sh
cmake -S . -B build-release -DDDS_CDR_BUILD_TESTS=ON -DDDS_CDR_BUILD_FASTCDR_INTEROP=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-release -j5
ctest --test-dir build-release --output-on-failure -j4 --timeout 180 --output-junit release.xml
cmake -S . -B build-san -DDDS_CDR_BUILD_TESTS=ON -DDDS_CDR_BUILD_FASTCDR_INTEROP=OFF -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_CXX_FLAGS=-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie' '-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined -no-pie'
cmake --build build-san -j5
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ctest --test-dir build-san --output-on-failure -j4 --timeout 180 --output-junit san.xml
```

## Gate
Current Linux standalone full regression passed, superseding earlier focused-only limitation. CDR-110 full current local suite and original fuzz sanitizer execution complete; remaining coverage-guided fuzzing, Windows, actual native BE and 32-bit if supported, current vendor and actual UMAA/DSS integration remain unverified. D-05 explicit schema work policy and 64 MiB composite test, CDR-104/106 performance investigations, matched baseline performance, targeted independent delta review and final acceptance remain. No release freeze. Do not rerun Actions or request whole Claude review. No new external transmission or paid resources.
