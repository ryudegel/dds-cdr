# Phase 2 compiled slot candidate evidence
Base fe4950c9936a5c674a942ec4c838f4a213a8f280. Archive SHA256 e9dbfa8f1aee041940d43ccdc495a349093c7121f4e418f09d5c78d3e9d72a9f, blob b52528c6219c7f061c1312a977315e3d615c6687. Original logs and raw benchmark CSV; extract tar -xJf originals.tar.xz and sha256sum -c SHA256SUMS.txt. Replay from repo root in fresh paths:
```sh
cmake -S serialization -B /tmp/p2slots-release -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2slots-release -j 8
ctest --test-dir /tmp/p2slots-release -V
/tmp/p2slots-release/bench_slot_plan
cmake -S serialization -B /tmp/p2slots-san -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2slots-san -j 8
ctest --test-dir /tmp/p2slots-san -V
```
3/3 both. Benchmark uses identical 64 uint32 fields, actual equality asserted, 5 rotating-order runs, 10000 samples per path per run, warmup 500. Values are median of run means, not sample-level latency percentiles. Static array/map are synthetic, no product benchmark; bind-each includes slot view construction, prebound excludes it. No measured deserialize timing. Existing core paths byte-identical locally. Changed tested blobs:
758c7d0fca715fcbbe93ec647df2b0b9a8eb8061  serialization/CMakeLists.txt
c8b7dc8cade14180a0d26ceb2557c77dca73fa4d  serialization/include/dds/serialization/FinalPlan.h
a2f9d43e204f0c1a4bfba9b8309445fa288aece7  serialization/include/dds/serialization/SlotFinalPlan.h
3f2c32f4e9506b1176cb0f41fdb87bc427f64a19  serialization/src/FinalPlan.cpp
2eb226082b26c2c0ece667e6060a9e832f9b12d4  serialization/tests/test_slot_final_plan.cpp
f8b315e4b4f20f46654da4ef7c99f2eac964a893  serialization/tests/bench_slot_plan.cpp
No new actual DSS, XTypes or vendor integration, parser extension or full core suite. No final API/ABI claim.
