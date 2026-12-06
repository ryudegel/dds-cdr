# Initial FINAL prototype evidence
Local Linux x86_64. ZIP SHA256 eb5e549a815b60e1510e077dbd3040648d593f46cb1a0c8f05222fdad1e22560 matched phase-1 backup. All 72 candidate blobs verified with Git SHA1 manifest before builds. Existing files untouched. Four new source/build/test blobs: CMakeLists.txt 233fed03cb74003279c29dfddb89dbc556320459; FinalPlan.h ab00ed866c024017bcfa0b524f112d4598e60a61; FinalPlan.cpp 1547e23ca464b14c06cc87630cb57d4ed5148f7e; test_final_plan.cpp a269aae304e426b5f7ceadd7806e104373085414.
Replay from repo root:
```sh
cmake -S serialization -B /tmp/p2build -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2build -j 8
ctest --test-dir /tmp/p2build -V
cmake -S serialization -B /tmp/p2san -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2san -j 8
ctest --test-dir /tmp/p2san -V
```
Both command chains exited 0. GCC Release 1/1, Clang ASan/UBSan Debug 1/1; each 16 combinations (4 wire modes x 4 payload sizes), single U32 independent golden per wire mode, low-level direct equivalence, static/runtime synthetic models, size, roundtrip, truncation and work budget rollback, output failure preservation, injected factory bad_alloc, strict invalid UTF8 rejection vs local Basic, duplicate id rejection. Not full allocator fault injection. No actual DSS/UMAA or RTI SDK. No new full core regression/fuzz/performance campaign in this checkpoint. All seven original logs hash verified on transfer:
```
cd5035b689f7199313b7ed72a754025cf43a4fcefa8ae34ce69cbda82c3d18e8  build.log
fcf74ae49d829c65c6da950bf1cd1110ab1be72c9636df73758a91f875f2bf13  configure.log
22fa1d3bbadd1065a5719ce6cbd565c0b50d42d013ada3d85ce82e18924aca58  environment.log
d7dd94b0b9efd1b68f03b912e2b5e86453316fa3320be95e29d486d37d1cc0bd  framework.log
9698ca7dd80ecdc271378c20ad1f2ba6ae8e0a88d65d80a8043cfacd1a998344  san-build.log
dbbd3db9153e4171e81d61ebaf8281673229d6db71d265c5ec2a6a3e861b7c19  san-configure.log
4a0b6f5e5d46fc19427907eb71bc62c67265462ce53de777778a14cbe6ecf3b7  san-framework.log
```
