# Naming regression checkpoint
Base 37a7a6bc61b0f5c128a573a6537ba3a770728957. Actual source rename, no wire change, phase1 core byte-identical. GCC Release 5/5, Clang ASan/UBSan 5/5, minimal consumers 4/4, original DSS schema binding 1/1 with compatibility aliases. Rebuild required. Archive original CTest logs, source hashes, environment and core diff. SHA256 f3b2739712970bed60a7d6fbd84c137aa8488cb5020af1f672ffe80e91e95c72. Full local logs SHA256 31692b7438168491e2a5172cde2851efca87dbbe861a50fd67c81d302a66a753. Replay same commands as phase2-collections README, using this commit. DSS adapter replay: from pinned DynamicType c4d64f1 checkout, cmake -G Ninja -S adapters/dds_cdr/schema_binding -B build-binding -DDSS_SCHEMA_BINDING_TESTS=ON -DDDS_CDR_SOURCE=/local/dds-cdr -DCMAKE_BUILD_TYPE=Release; build and ctest -V. Partial local exact-header/adapter snapshot used here. No full product or binary ABI validation. Tested changed blobs:
b7e0e2bfd6be5a9b587c3c45d5cce76dbcb30dfd  serialization/CMakeLists.txt
99096f81cd2d4aae557b61c0eb0dce2255a74304  serialization/include/dds/serialization/FinalPlan.h
eda91e5bcda69bf275aceb3a958ea2c6d1fb891a  serialization/include/dds/serialization/PrimitiveCollection.h
4fc2689e9327bde62c243fee34f6d97e20f48e21  serialization/include/dds/serialization/SerializationPlan.h
c190ba9012d43123685b874c4b95f391ba7c01ea  serialization/include/dds/serialization/SlotFinalPlan.h
eb7ed8e7424a84d52424a7c51b3a8d0999ca9a1e  serialization/include/dds/serialization/SlotSerializationPlan.h
0142554efb91f8f97ea2f2a9be775aee463ed80d  serialization/src/SerializationPlan.cpp
118a5baa5131a1ac5675855e251693d56e03add4  serialization/tests/bench_slot_plan.cpp
aea08741a65c9805a93e4529befd26f58dbc253b  serialization/tests/consumers/static_sample.cpp
e6eb3167f370d7e1e9db17441b8809dfb45781c4  serialization/tests/test_collection_plan.cpp
e4b68d663f43d51cb66d372ba3872e9c0cec8cdc  serialization/tests/test_scalar_plan.cpp
2ff327dcf44aa1738a4c24043d9cd9d5a834c641  serialization/tests/test_typed_plan.cpp
eabd76be52a49809700bdbb37336cc6fba725a5d  evidence/phase2-naming/20261206/originals.tar.xz
