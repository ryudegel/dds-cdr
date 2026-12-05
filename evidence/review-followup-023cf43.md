# Local follow-up evidence — 023cf43
Linux x86_64 GCC Debian 14.2.0-19. Exact source was reconstructed from individual private connector reads, and original Git blob hashes checked. Only the dependency subset for the new focused test was locally restored: CdrBuffer.cpp 201ba5f20fa175f9287920432749501405985781, CdrBufferStorage.cpp 785e8fa001a7a5ae994a19812f58d2c0102de24d, Encapsulation.cpp 26c35bb9db6be4cb6f4a8c94983def340d3b66c2; Xcdr1/2Codec.cpp originals ba81d28bdeea65e643a21caa3aea66ec7430248f/faced24db5ee2ff2b941607756e3440c0b678d79; original CdrBuffer.h 583923baaa547ab6be26c28b8e1a4de8a3923a0e, Xcdr1/2Codec.h 1b77d6a39b963f769c1e61313177fd51650fdcdb/39e677cfba07a8c754c7cd54d562691f66ae7b2d, Encapsulation.h 05f6ff4eae5b8df76d57156dc16f2084b077ca6b, DecodeBudget.h 60c8e28298c707011e8805b9683cd493ffccb9f6 and UnicodeValidation.h eb9b930897c157d8fbdcde0056c47b434d73ba20. All five committed changed files were compared against locally tested blob hashes before main update. No full source checkout/build.
 
Focused test (new test_review_followup.cpp) Release -O3 -DNDEBUG and ASan+UBSan -O1 -g both PASS; g++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/{CdrBuffer,CdrBufferStorage,Encapsulation,Xcdr1Codec,Xcdr2Codec}.cpp tests/test_review_followup.cpp; sanitizer flags -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie. New CMake target registered after direct test, not CMake-built yet.
 
Unicode standalone comparison 13,595,246 cases passed in Release and ASan/UBSan separately, including unaligned offsets 0..15, all byte substitutions on short ASCII, valid/invalid multibyte, truncations, random mutations, 64KiB/1MiB/10MiB NUL boundaries. Exact old validator namespace-renamed, exact new header. Nine interleaved batches, median, 8 MiB total bytes per batch or minimum four calls; timings are validation only, not codec or product latency. First candidate probing every ASCII run had mixed regression (speedup 0.735–0.847), rejected. Selected prefix-only path (size>=32) data in CSV. No stable confidence intervals/CPU pinning; 8-byte mixed ~4.3% slower in this sample, 8-byte ASCII ~1.1% slower; do not claim universal no regression. No new vendor/Windows/full regression.
 
Reproduce differential and performance from repo root:
```sh
mkdir -p /tmp/cdr-utf8-review
git show f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704:include/dds/cdr/detail/UnicodeValidation.h | sed 's/namespace dds::cdr::detail/namespace baseline/' > /tmp/cdr-utf8-review/baseline.h
g++ -std=c++17 -Wall -Wextra -Werror -O3 -DNDEBUG -Iinclude/dds/cdr/detail -I/tmp/cdr-utf8-review evidence/utf8-validation-compare.cpp -o /tmp/cdr-utf8-review/compare
/tmp/cdr-utf8-review/compare
```
Use -DNO_BENCH and sanitizer flags above for differential-only sanitizer run.
