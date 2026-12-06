# Direct byte sequence decode regression and benchmark
Base 99fc32ba9f9140193fae61e4add985c4d39ea0fe. Archive SHA256 dc415bb53fa9b7f33f8860c32714f99ea10fab14eac204441c86c52453ab3c97, git blob c86b7a9fa85b9b0e18198787cc7d319350ce285e. Extract and sha256sum -c SHA256SUMS.txt. Original failed test (test bound), successful final GCC/Clang build/test, raw six benchmark CSVs, comparison and environment logs included. Replay GCC/Clang using prior phase2 naming build instructions. For fair comparison compile same tests/bench_octet_sequence.cpp against each revision's matching headers and libdds_serialization.a using g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror; taskset -c 2 each executable, three alternating invocations each. Public staged deserialize and reusable independent stage measured separately; no general zero-copy or actual DSS claim. Candidate benchmark target available with DDS_SERIALIZATION_BUILD_TESTS=ON. Tested blobs:
41fcc498907e7b10d3ba326b99f0e6848e5235d5  serialization/include/dds/serialization/PrimitiveCollection.h
f11a6d49d2ea50fc941252a7b7c830bf7473f0b1  serialization/src/SerializationPlan.cpp
e1820e666d0d278d43a570fe0c0c85033f790fa2  serialization/tests/test_collection_plan.cpp
ab599ec2bb159c60aeb9cfb590e514f4e2eb1822  serialization/CMakeLists.txt
f3052c7189e24ccf41830a53c3c47286a9a60a14  serialization/tests/bench_octet_sequence.cpp
c86b7a9fa85b9b0e18198787cc7d319350ce285e  evidence/phase2-octet-decode/20261206/originals.tar.xz
