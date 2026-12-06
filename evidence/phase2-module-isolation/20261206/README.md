# Minimal consumer isolation evidence
Base 7c98502fa197a9ee3c75f5c2f609c43cf46e2caf. GCC 14.2 Release four modes and framework regression; Clang 17 Debug ASan/UBSan framework regression. Archive SHA256 a94d9520c7f7c29cafd1fce10bc5c25c965719bd39368c7208bb937d06e3e998, 5800 bytes, git blob 7bded39356b7d892abece78192626ca04707c327. Extract with tar -xJf originals.tar.xz, verify sha256sum -c SHA256SUMS.txt. From repository root (fresh directories):
```sh
for mode in core serializer combined shared; do
  cmake -G Ninja -S serialization/tests/consumers -B /tmp/p2iso-$mode -DCONSUMER_MODE=$mode -DCMAKE_BUILD_TYPE=Release
  cmake --build /tmp/p2iso-$mode -j 8
  ctest --test-dir /tmp/p2iso-$mode --output-on-failure
done
cmake -G Ninja -S serialization -B /tmp/p2iso-release -DCMAKE_BUILD_TYPE=Release -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2iso-release -j 8
ctest --test-dir /tmp/p2iso-release --output-on-failure
cmake -G Ninja -S serialization -B /tmp/p2iso-san -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++ '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' -DDDS_SERIALIZATION_BUILD_TESTS=ON
cmake --build /tmp/p2iso-san -j 8
ctest --test-dir /tmp/p2iso-san --output-on-failure
```
Linux-only symbol checks: nm --defined-only on each executable (shared mode: libconsumer_module.so), count _ZN3dds3cdr9CdrBufferC1ENS0_10CdrVersionENS0_10EndiannessEm exactly once; nm --defined-only -C core consumer no dds::serialization; nm -D --defined-only -C shared library no dds::cdr:: or dds::serialization:: and exported dds_consumer_check. ninja -t deps for static_sample.cpp.o excludes the three removed codec headers. Link commands, dependency closure and raw build/test logs archived. No claim of full ABI comparison or native Windows. Core subtree and root CMake byte-identical to slot checkpoint. Tested blob IDs:
cbcd1ea5f472529f78392919ac43bbbce1b419bd  serialization/CMakeLists.txt
0179e54a40247b4536e4bcd254fe3816aa8f6d9a  serialization/include/dds/serialization/FinalPlan.h
e44d0220726735b4ab966b2e61068e3e440d928e  serialization/src/FinalPlan.cpp
263c21f836d836bec4e5295124e9981341e222d7  serialization/tests/test_final_plan.cpp
869f8bb69d5c2b427a47d891ba6c03f55c3a7037  serialization/tests/test_typed_plan.cpp
ef174a04320dd185e0c3a3fd68103b5bcc9b6589  serialization/tests/test_slot_final_plan.cpp
0fd9e8880b7ea2189744f76a47b72db80467efdc  serialization/tests/consumers/CMakeLists.txt
ddf2b19227bbe184ac0eb603ec4fc167e1f71e00  serialization/tests/consumers/combined.cpp
279c047c97a9a15e72439d1cd48be45e86170f05  serialization/tests/consumers/core.cpp
75bec6f335e5ad99ecb6b9ac8849713da2b692e5  serialization/tests/consumers/shared.cpp
9fb1745823c99c2180de2a59ea4fe224e32da3f6  serialization/tests/consumers/shared_client.cpp
1b67793ae9d60a5e4bc22fcc7a6f00ba92c04678  serialization/tests/consumers/static_sample.cpp
7bded39356b7d892abece78192626ca04707c327  evidence/phase2-module-isolation/20261206/originals.tar.xz
