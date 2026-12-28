# DCR-770 · scalar call overhead

Baseline 1ea43a3dc4216c42c046117fe97c39baeadb796d (same scalar code as 9bf67f57). GCC 14.2.0 Linux x86-64. The scalar read and write operations share the padding calculation with the existing padding method. They call the translation-unit range check directly to avoid repeated interposable calls. Borrowed input and retained owned capacity both remain protected. No wire or API change.

For an isolated checkout copy the three scripts here to its root, create out/, and build every src/*.cpp as out/<filename>.o with g++ -std=c++17 -O3 -DNDEBUG -fPIC -Iinclude -c. Use the baseline CdrBuffer.cpp object for out/base.a and keep other objects identical. Run bash evaluate.sh, bash test.sh and bash san.sh from that root. The scripts use CPU 2 and disable leak detection for the sanitizer run. Compare SHA256SUMS from the root after restoring these evidence files to their recorded relative paths.

Six alternating pairs of tests/bench_scalar.cpp. Median over 240 recorded cells per mode in ns/op, including reset or seek. Write 25.15 → 19.87, read 15.86 → 14.44. These are local measurements, not end-to-end DDS performance. 36 standalone functional executables and 6 focused ASan/UBSan checks passed. Windows, leak detection and downstream CI remain separate.
