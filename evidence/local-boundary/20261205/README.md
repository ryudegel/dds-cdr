# Local portable and consumer boundary checkpoint

Source production d3c7a25f8e92605dbfe1505561ef101f092c1de1; main ee11f086dffac987d57424cd27455a19b7bc81c9. All 22 production file Git hashes checked against remote identities. No production code edits. Clang static analyzer 10 translation units, no diagnostics (not independent review or proof). Linux x86_64 Clang Release -U__SSE2__ forces portable Unicode source branch, CTest 39/39 PASS 16.02s. This does not disable hardware SIMD generally or establish native ARM/BE execution. No new ASan/UBSan run.

Linux diagnostic consumer: use existing OBJECT library with hidden visibility, build separate consumer shared library exposing cdr_probe, external client uses only that C API. CTest 1/1, golden uint32 LE success and two output-preserving failure cases. No core symbols in dynamic export list, weak STL symbols remain; NEEDED only libstdc++, libgcc_s, libc. Not actual DSS, XTypes or vendor integration.

Reproduction from repo root, using bash and clean build paths:
```bash
S="$PWD"
E="$S/evidence/local-boundary/20261205"
for f in src/*.cpp; do clang++ --analyze -std=c++17 -Iinclude -Wall -Wextra -Xanalyzer -analyzer-output=text "$f"; done
cmake -G Ninja -S "$S" -B /tmp/cdr-portable -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_FLAGS=-U__SSE2__
cmake --build /tmp/cdr-portable --parallel 4
ctest --test-dir /tmp/cdr-portable --no-tests=error --output-on-failure
cmake -G Ninja -S "$E/consumer" -B /tmp/cdr-consumer -DCMAKE_BUILD_TYPE=Release -DCDR_SOURCE="$S"
cmake --build /tmp/cdr-consumer --parallel 4
ctest --test-dir /tmp/cdr-consumer --no-tests=error --output-on-failure
nm -D --defined-only /tmp/cdr-consumer/libconsumer.so
readelf -d /tmp/cdr-consumer/libconsumer.so
```
Original selected-logs.tar.xz contains ctest-portable.log and consumer-needed.log, SHA256 3f48160da9b2e77b747fd784e136af663aef4a2602ee766c31ca62e0c6b4aaaf; Git blob 6c1bf515239d4457eba99dbf8d73d02169f06f40. Original static analyzer and consumer CTest/export logs stored separately with exact local blob identities. Complete local raw evidence archive dds-cdr-local-boundary-validation.tar.xz SHA256 70caf785876a2ce7de00887136fae40b8ed175c4ebbe314523f858057463894b, includes all original build/config/JUnit/CTest/symbol logs, exact source/repro and SHA256 manifest. Remaining archive not yet transferred to GitHub; preserve user attachment and historical evidence backlog.

Owner decision: defer unavailable vendor/target tests until environment built, proceed with module/adapter development. No waiver of final acceptance. Next consumer-owned adapter prototype and review triage; no Actions.
