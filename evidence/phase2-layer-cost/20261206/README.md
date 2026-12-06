# Optional serialization workspace and layer overhead
Baseline 372deb409157bd8b69ba27bd4e3a5c148cfd55e4. GCC Release 6/6, Clang ASan/UBSan 6/6, isolated consumers 4/4. Actual core code unchanged. Archive SHA256 9d9da6e2acf0c13e0acd5a46c0b42a3706a755ecd2dc040f38f552dce1ef414b, git blob fa8774b310df8c75a320e2ea7d959b8c259cc8d8, 5060 bytes. This selected archive includes raw three layer CSVs, initial workspace measurement, summary CSVs, final CTest logs, source hashes and core diff. Full local archive SHA256 8a8d01250898ab14c4813f0840452b7c8fc7c9a67b253fc8e5df9035f94ad650 includes all repetitions and isolation/build/env logs. Replay same Release/ASan and consumer build commands as previous checkpoint. Pin CPU2 in this environment (choose an allowed CPU elsewhere), run benchmarks sequentially:
```sh
cmake -G Ninja -S serialization -B build-workspace -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build build-workspace
ctest --test-dir build-workspace -V
for i in 1 2 3; do
  taskset -c 2 build-workspace/bench_serialization_workspace > workspace-$i.csv
  taskset -c 2 build-workspace/bench_layer_cost > layer-$i.csv
done
# Build baseline 372deb4 separately with same compiler/flags; alternate
# baseline/candidate bench_slot_plan three invocations each.
```
Compare medians of per-run means, do not claim latency percentiles or final product results. Reuse workspace is exclusive synchronous, options fixed, no extra wire copy at publication, memory retained. Direct raw benchmark omits schema checks. Tests/benchmark scope and observed overhead in DEVELOPMENT_STATUS. No new collection support, actual UMAA runtime or full product conformance claim. Tested blob IDs:
f5423037af14565ce7a37a5f3a588fa09efe019f  serialization/include/dds/serialization/SerializationPlan.h
3b7d23000ae5822821ad939f05bb3e18e20209ae  serialization/include/dds/serialization/SlotSerializationPlan.h
4aa0c66e501e7dc02f0c2eff20d04a4ad1308782  serialization/src/SerializationPlan.cpp
8295df31f33e65f573a935af906c5914dfe9a90d  serialization/CMakeLists.txt
bd0b4469a2f0ecc18423f470cb58e97a85f80d38  serialization/tests/test_serialization_workspace.cpp
c21e7e9b5ad6fe8c048d4cb61530c67873c79a60  serialization/tests/bench_serialization_workspace.cpp
be6d6d814969e2a97070ea303acbd7bc18d09480  serialization/tests/bench_layer_cost.cpp
fa8774b310df8c75a320e2ea7d959b8c259cc8d8  evidence/phase2-layer-cost/20261206/originals.tar.xz
