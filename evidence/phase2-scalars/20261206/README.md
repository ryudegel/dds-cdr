# Extended scalar candidate verification
Baseline 3116c130d0750d710c3efa55a7385593f0c95092. GCC Release and Clang ASan/UBSan 4/4 each. Archive SHA256 05bcf2ada42583e55af56054a96989ca57ee64958272c0f7afa09631336e2aea, 4440 bytes, git blob d04e3eae1c507d312c4c0a9c2cdf6199e6cd6cdb. Extract tar -xJf originals.tar.xz; sha256sum -c SHA256SUMS.txt. Build from pinned local source:
```sh
cmake -G Ninja -S serialization -B /tmp/p2scalaropt-release -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2scalaropt-release -j5
ctest --test-dir /tmp/p2scalaropt-release -V
cmake -G Ninja -S serialization -B /tmp/p2scalaropt-san -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2scalaropt-san -j5
ctest --test-dir /tmp/p2scalaropt-san -V
# Build baseline 3116c13 with same Release flags in a separate directory.
# Alternate taskset -c 2 baseline and candidate bench_slot_plan, 3 invocations each.
```
Median of 15 run means for each condition. 12 size/serialize paths -3.5% to +2.9%; synthetic only; no deserialize timing or product acceptance. Earlier candidate was held back due to roughly 9-10% regression; U32/U64 fast path improves recheck. No source change to phase1 core. Actual parser/UMAA/product/Windows/vendor tests not performed. Tested blob IDs:
9949b422f2a6ecf01764d9d4a29e8afe2227f95d  serialization/CMakeLists.txt
9bcd55d007a964cf679b4cd4b9d97ee82487b42b  serialization/include/dds/serialization/FinalPlan.h
93bb85ce5c414ddb7e7ae5fc8ad5f6f6cf0f9d5e  serialization/src/FinalPlan.cpp
cdf03774448f84b1bbbb53f7e3a77c38080d5b12  serialization/tests/test_scalar_plan.cpp
d04e3eae1c507d312c4c0a9c2cdf6199e6cd6cdb  evidence/phase2-scalars/20261206/originals.tar.xz
