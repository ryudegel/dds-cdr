# Local review follow-up evidence: fb36e7d (2026-12-05)

Environment: Linux x86_64 LE, AMD EPYC 9V74 virtual CPU, GCC 14.2.0-19. All ten production .cpp and 12 headers matched Git blob SHA of fb36e7d2ec1b35e651d400085f3fb7678e555888. Direct strict C++17 compile, no network/CI. Focused regression tests test_xcdr1_compat_options and test_finalize_origin passed Release and ASan+UBSan. 1848 and 540 matrix conditions respectively; these are conditions, not separate CTest executables. Full current suite not executed.

## Reproduction of focused tests
```sh
mkdir -p /tmp/cdr-local
for t in test_xcdr1_compat_options test_finalize_origin; do
 g++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Werror -Iinclude src/*.cpp tests/$t.cpp -o /tmp/cdr-local/$t && /tmp/cdr-local/$t || exit 1
 g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie -Iinclude src/*.cpp tests/$t.cpp -o /tmp/cdr-local/$t-san && /tmp/cdr-local/$t-san || exit 1
done
```

## Rejected performance experiments
Wstring baseline 9b89570 (ValueCodec.cpp 565d0436967d89d1ec8a3c5fef9d241ca1520577); candidate blob 7e054e4b88a4140266804f05133147ca12d774db. Replace only fresh allocation read_wstring path with reserve(count), 2048 char16_t stack chunk, copy_validated_array, append, then existing validation/commit. Reuse paths unchanged. Benchmark probe blob bffc46c11adc0764598ccdbe6b71c8849ec0668b. Seven rounds with alternating executable order; 8MiB aggregate bytes per batch or minimum four repetitions. 120 conditions, 1680 data rows. Fresh path median of per-condition new/old median timing ratios 0.975689; range 0.861066–1.329351. This experiment is not adopted; does not resolve cleared-reuse optimization. No stable CI/CPU isolation or uncertainty interval. Fresh path checks decoded size; same-size/cleared reuse compares values after warmup. Benchmark not a full correctness test.

| Fresh wstring bytes | Median ratio | Min | Max |
|---:|---:|---:|---:|
|128|0.874686|0.861066|0.895077|
|65536|0.990345|0.955415|1.026644|
|131072|0.981119|0.969967|1.329351|
|1048576|0.951786|0.887850|1.222121|
|10485760|0.977330|0.950123|1.025818|

BE array baseline fb36e7d CdrBuffer.cpp 5a1eb5b63e0cf0ec7013fe5752221583fb135e36. Candidate blobs 512=20f6e32f4a80875c6c0ae4d7ded9f488dd1912ad; 4096=3bdc7466e21edc1b5555f84e004654e93a5c5697. Only reverse reserved path changes condition from len>=16384 to len>=16384 OR (len>=threshold AND enough capacity). No fresh path change. Benchmark probe blob 91ac26ffcfc0cd5c12d635914d3292d16ff6ed5f. 512 conditions (2 versions, 2 orders, widths 2/4/8/16, 8 sizes, fresh/reserved, prefix 0/1). Nine rotated rounds; 1MiB aggregate bytes per batch or minimum four repetitions. 13,824 data rows. Golden bytes for each condition checked before timing. Both rejected. Affected-region median ratios 512=1.051105 (64 conditions) and 4096=1.035337 (48), worst 1.213612 and 1.133124. Lower is better. These are local synthetic measurements, not product throughput.

| Reserved BE bytes | 512 median ratio | 4096 median ratio |
|---:|---:|---:|
|128|1.006|0.993|
|512|1.166|1.008|
|4096|1.036|1.048|
|8192|1.005|0.995|
|16368|1.058|1.053|
|16384|0.982|0.987|
|131072|0.994|0.988|
|1048576|1.020|1.008|

Raw files in private conversation attachment (not uploaded into Git):
- wstring-raw.csv SHA256 4c23e1e75fddb9d6e833719e4ba96eba7dbd3a08152bdcff08d0e9401ea19605
- wstring-summary.csv SHA256 1ee6804efc960554c4cac0a5f049684e6e7adb4001e3bb84ebf6354592211d55
- be-raw.csv SHA256 27b298bd6de6e56324f797b2e0d7bfeee1f7b35c25ac53c892f29112bc178ff5
- be-summary.csv SHA256 e0343a596c1fc00c953f0cbdac43287239a84d49796be1a38134dae6d8b116b7
- dds-cdr-fb36e7d-local-validation.zip SHA256 374425da0d9491d5512c6e5103d09901b0f8a71890f81600295e9b15666ac077, includes all raw data, exact core snapshot and focused tests, probes and rejected patches. Evidence not a full repo or complete regression claim.

No new Actions, no vendor or Windows test. CDR-104/106 stay open, no blanket no-regression claim. Remaining D-05 budget policy, CDR-110 coverage/full regression and independent review gate. CDR-107 strict zero-tail policy documented, further vendor-specific behavior requires evidence.
