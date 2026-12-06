# Typed FINAL checkpoint evidence (2026-12-06)
Base f7754ecc2bf6bceb4588c8aa615a17a80dc06285. Original archive (15 raw logs/exit files + SHA256SUMS.txt) SHA256 38a2ec50adc1a6fc6f223c13d66b101a3c875476290af4bafcdabadb84f41487, blob 7cc4eaf8d48f6d1950c56fc308576f000d0dbdc3. Original output not reconstructed. Extract with tar -xJf originals.tar.xz, then sha256sum -c SHA256SUMS.txt. Replay from repository root, use fresh build paths:
```sh
cmake -S serialization -B /tmp/p2typed-release -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2typed-release -j 8
ctest --test-dir /tmp/p2typed-release -V
cmake -S serialization -B /tmp/p2typed-san -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2typed-san -j 8
ctest --test-dir /tmp/p2typed-san -V
cmake -S . -B /tmp/p2typed-core -DCMAKE_BUILD_TYPE=Release -DDDS_CDR_BUILD_TESTS=ON
cmake --build /tmp/p2typed-core -j 8
ctest --test-dir /tmp/p2typed-core --output-on-failure
```
Results 2/2 Release framework, 2/2 sanitized framework, 40/40 Release core; all exit 0. 72/72 previous documented phase-1 source/build/test blobs match local manifest. Source/build/test changed blobs:
b5b1be6d3a1ff2f61e47e0e3a325835ad65e8d63  serialization/CMakeLists.txt
744f927ed8eb01543dd8bbef5502b9cb6f223ef4  serialization/include/dds/serialization/FinalPlan.h
33cd2dbdb2e32a204077e2c8109981f2cd394787  serialization/src/FinalPlan.cpp
c1fbc30eec356e626fdc5348c3006973f15b21bd  serialization/tests/test_typed_plan.cpp
Historical test_final_plan.cpp remains a269aae304e426b5f7ceadd7806e104373085414. No new vendor tests or performance claims; timings are suite wall times, not API benchmark. Callback bad_alloc is injected, not exhaustive allocator fault coverage. Typed access cannot establish lifetime/ownership or same-kind semantic field identity. The 28-bit range check is a subset of full XTypes member-ID validation, not normative certification. No production integration or independent review yet.
