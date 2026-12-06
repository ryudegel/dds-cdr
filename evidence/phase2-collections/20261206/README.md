# Fixed-width bulk collection candidate verification
Baseline 9041b489b3f11654cdb54331cdd33b4043d47034. GCC Release 5/5; Clang ASan/UBSan 5/5; four standalone Release consumers 4/4. Archive 3388 bytes, SHA256 706f26e776be6a1cf02ca7ad9db852964654872ad4d2583e2769e1cd6128f8ad; Git blob 19926bb6f901211b20a89c809ea7cc81607b9e7a. Contains exact original final framework CTest logs, six raw benchmark CSVs, comparison.csv, environment and core-diff logs. Full local evidence archive SHA256 f8a1051e06fd5c0038652248e659f6431a525086b47408017dc9b17c2ad0e4af includes build and isolation logs; not in this repository commit. Replay:
```sh
cmake -G Ninja -S serialization -B build-collections -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build build-collections
ctest --test-dir build-collections -V
cmake -G Ninja -S serialization -B build-collections-san -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build build-collections-san
ctest --test-dir build-collections-san -V
for mode in core serializer combined shared; do
  cmake -G Ninja -S serialization/tests/consumers -B build-consumer-$mode -DCONSUMER_MODE=$mode -DCMAKE_BUILD_TYPE=Release
  cmake --build build-consumer-$mode
  ctest --test-dir build-consumer-$mode --output-on-failure
done
# Build baseline 9041b48 in a separate Release directory with identical flags.
# Alternate taskset -c 2 baseline and candidate bench_slot_plan, 3 invocations each.
```
12 scalar paths median of 15 per-run means -2.02% to +2.57%; not collection performance or per-sample p99. Actual test scopes/limitations in DEVELOPMENT_STATUS. Sequence decode has an extra host-order byte-vector to typed-vector copy; future optimization. Static/runtime examples are synthetic and not actual generated UMAA or XTypes DynamicData. No full core, native Windows, vendor or legacy DSS execution. Tested blob IDs:
f2ec30a72c3f658414a66f79ef74bccadcf69bb0  serialization/CMakeLists.txt
dc96f62492279972d4c9da7634f28f7a4252a2bc  serialization/include/dds/serialization/FinalPlan.h
b579a38681208f4a00a16a89f1e83b1fb6c6c6cb  serialization/include/dds/serialization/PrimitiveCollection.h
110c869dd1aab3cd84a50ad3f1fe460347e40d60  serialization/src/FinalPlan.cpp
d4a442006e0ff5f20651b2bbbf6834e5ba1ba74e  serialization/tests/test_collection_plan.cpp
19926bb6f901211b20a89c809ea7cc81607b9e7a  evidence/phase2-collections/20261206/test-and-benchmark-originals.tar.xz
