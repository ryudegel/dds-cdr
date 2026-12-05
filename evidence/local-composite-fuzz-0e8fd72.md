# Local composite budget and coverage-guided fuzzing — 2026-12-05
Validated test commit 0e8fd72de87d635ce505be0d192a00d2cc86c8a5; 22 production blobs unchanged from the previously fully tested 33f658e/fb36e7d core. All 66 original standalone files verified against prior manifest and Git; four updated/new files (CMake, composite test, harness, seed generator) compared against local tested Git blob hashes before publication. No production or ABI change.

## D-05: explicit schema policy and 64 MiB composite decode
The existing API is sufficient for this fixed-schema case. Keep default callback/member work budget 1,000,000 and split bulk byte budget; do not automatically raise from untrusted wire counts. Adapter sets total sample cap including framing, explicit maximum callback/member count including nested work (not just top-level count), cumulative bulk/string bytes, and transaction/limit depth. Enforce IDL schema recursion depth separately; bound each collection and supply conservative min_element_bytes. Zero-byte counted elements must still charge work. Configure only at idle and from trusted schema/peer/application policy; if sizes exceed representable arithmetic or policy, reject. Stage complete sample and publish only after successful framing/decoding; staging can change on failure. D-05 fixed-schema validation complete; actual DSS schema-aware resource plan remains an adapter integration requirement, not blanket default change. Scalar read byte cost is bounded by wire cap and callback count; bulk_bytes is not total wire length.

test_composite_budget.cpp: independent sequence<FINAL struct {uint32 a; uint32 b;}> byte fixtures, 8,388,608 elements (64 MiB payload plus 4/8-byte framing); verify both values per element and accumulated count/sum, both versions/orders. Default budget, count-1, bound-1, truncation reject before any element callback. Exact budget passes; final corrupt record fails after count-1 callbacks, atomic publication/cursor/work budget restored. Zero-byte FINAL counted sequence still charged. All 4 combinations passed Release (1.45s direct) and ASan+UBSan (27.88s direct). This is streaming synthetic validation into a small aggregate state, not materialization of an entire DynamicType object or actual UMAA test.

Release original CMake rebuild and full CTest: 37/37, 33 functional +4 benchmarks, 8.31s. Sanitizer CMake rebuild succeeded; full rerun was tool-time-limited with 35/37 observed passed (fuzz/composite not completed in that invocation); separate direct sanitizer composite completed PASS and previous exact unchanged 36/36 ASan/UBSan evidence at 33f658e remains valid. Do not claim a single new 37/37 sanitizer CTest run. No failure or sanitizer diagnostic observed in completed tests. Current CMake standalone target registered; no new Actions.

## CDR-110: instrumented local libFuzzer
Clang 17 x86_64, all ten core implementations built with C++17 strict warnings, -O1 -g -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer. Linker emits an eh_frame_hdr diagnostic for libclang_rt.fuzzer.a (same as earlier tool smoke), exit 0 and executable ran. Harness tests 16 decoding selections, XCDR versions/orders, explicit compatibility policies, both map profiles, owned vs borrowed inputs (same success/cursor/remaining, not full decoded output equality), header ID/range, selected destination/atomic preservation and failure work-budget rollback. Fixed 4096-byte payload cap, 128 work and bounded callback, no external I/O. 68 independent seed fixtures each run; some are deliberately incompatible/malformed; initial corpus minimized to 35. This is not a full schema generator or complete product coverage. LibFuzzer cov counts are instrumented PCs/features, not source coverage percent.

| seed | runs (libFuzzer count incl initialization) | initial cov | final cov | final ft | final live corpus | reported seconds | result |
|---:|---:|---:|---:|---:|---:|---:|---|
|20261205|200000|457|851|1483|294|1|PASS|
|20261206|1000000|457|884|1664|355|6|PASS|
|20261207|1000000|457|877|1629|336|5|PASS|

2,200,000 total reported runs, zero crash artifacts, no reported ASan/UBSan errors or timeouts. Each run independently starts from the same seeds; do not sum coverage or count both storage modes as distinct fuzz inputs. 3352 inline counters in combined instrumented core+harness executable. Recovered corpora contain all on-disk discoveries (not just final minimized in-memory corpus); logs and corpus archived privately. Previous 3M deterministic +99,503 new member cases remain separate. Long-running/target-specific/recursive schema fuzz and complete output semantic oracle not established; no claim exhaustive.

Reproduce from repo root (Clang/libFuzzer installed, no network/CI):
```sh
clang++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -Iinclude src/*.cpp tests/fuzz/fuzz_cdr.cpp -o /tmp/cdr-fuzz
for seed in 20261205 20261206 20261207; do
  dir=$(mktemp -d)
  python3 tests/fuzz/make_seeds.py "$dir"
  runs=1000000
  if [ "$seed" = 20261205 ]; then runs=200000; fi
  ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 /tmp/cdr-fuzz "$dir" -seed=$seed -runs=$runs -max_len=4098 -timeout=5 -rss_limit_mb=1024 -artifact_prefix="$dir/"
done
```
Run the composite test via normal CMake target cdr_composite_budget. Exact test sources and complete logs/corpora in conversation archive dds-cdr-0e8fd72-extended-validation.zip (69 source files, SHA256 9771647c47d217ea3ad395103dd5b63286b93c3cf7743fa11f8cae3f4006228e; local source manifest SHA256 a676e7206ef91e7f8230111a773974531c36e1d8d0a0d74c5f0f6f45c341eebc). No archive transmitted externally.

## Next
Matched baseline performance (ba20a73/f3ab31e) and review residuals CDR-104/106: keep current safe implementation until matched measurements justify changes; proceed module-level completion and adapter design while environment-dependent tests remain registered. Coverage-guided basic local campaign completed; Windows, native BE, actual vendors/RTI, actual UMAA/DSS tests still not newly executed; no claim current vendor conformance or final product signoff.
