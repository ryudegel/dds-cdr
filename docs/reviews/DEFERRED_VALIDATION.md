# Deferred / pending validation register

Owner clarified 2026-12-05: run everything feasible locally; only unavailable or unapproved tests are deferred. This register separates pending executable work from actual environment blockers. Reassess availability at each integration stage, retain exact-commit evidence, and distinguish module baseline from final product acceptance.

| ID | Test | State / reason | Trigger and acceptance criteria |
|---|---|---|---|
| DV-01 | Windows x64 MSVC | DEFERRED: Linux local environment; MSVC unavailable | Approved Windows environment: exact-candidate strict build and full applicable suite; sanitizer where supported |
| DV-02 | Native BE CPU | DEFERRED: x86_64 LE host, qemu-s390x not found on PATH | BE hardware/emulator if target scope requires; independent golden and applicable regressions. LE-host BE wire tests already pass but not native BE |
| DV-03 | 32-bit | CONDITIONAL: x64 target; 32-bit toolchain not confirmed | If target support is requested, establish toolchain and test size arithmetic and full applicable suite |
| DV-04 | Coverage-guided fuzzing | PENDING, feasible toolchain smoke: Clang 17 libFuzzer with ASan/UBSan trivial 10 runs completed; linker diagnostic noted. Actual core harness not executed in this turn | Run actual decoder harness locally, record seeds/corpus/runs/coverage and sanitizer findings; defer only unsupported extended scope |
| DV-05 | Additional open-source vendor raw/network interop | Reassess feasible offline SDKs; standard include directories /usr/include/fastcdr, /usr/include/dds and /usr/include/fastdds absent in quick local probe, not exhaustive SDK inventory | Pinned available vendor libraries; exact candidate raw and real DDS bidirectional evidence separate, >64 KiB and profiles. Historical 936 direct/42 grouped evolution/560 directional deliveries retained |
| DV-06 | RTI Connext | DEFERRED by prior owner decision | Owner approval and licensed SDK/environment; actual bidirectional test |
| DV-07 | Actual UMAA/DSS end-to-end | DEFERRED until actual IDL/sample data and adapter integration available; synthetic core tests remain feasible | Exact adapter/DSS integration, actual representative payloads, compatibility and old-vs-new serialize/deserialize time, allocation and throughput |
| DV-08 | Representative target hardware timing | DEFERRED until target available; local matched benchmark remains PENDING | Same workload/flags/hardware, repetitions and uncertainty, raw SHA-labelled evidence |
| DV-09 | GitHub Actions | DEFERRED by cost policy; not required for local tests | Explicit owner approval before dispatch or paid usage; all workflows manual-only |
| DV-10 | 64 MiB composite callback budget and local matched baseline | PENDING: locally feasible; not environment-deferred | Schema-aware explicit work/byte/depth limits, boundary rejection and rollback, exact-commit comparison |
| DV-11 | Current fixed candidate independent delta review | PENDING: after consolidated fixes, user supplies reviewer results | Gemini full review; quota-conscious Claude affected code only; disposition findings before final approval |

No new core regression results in this policy-only update. Earlier full local suite remains valid for 33f658e. Do not treat DEFERRED as PASS or silently waive product acceptance gates.

## 2026-12-05: Composite budget and instrumented fuzz campaign
Test commit 0e8fd72 adds 64MiB composite 8,388,608-element regression, libFuzzer harness and independent seed generator; no production changes. D-05 core fixed-schema proof: existing explicit split budget and min-element-byte preflight, count/size/depth limits from trusted schema; exact count passes both versions/orders, budget/bound/truncation/corrupt-last-element reject and restore atomic destination and cursor/budget; zero-byte elements charge work. Release and ASan/UBSan direct composite 4/4; actual product allocation and schema plan remain adapter integration. Current full Release CTest 37/37 (33 functional +4 benchmarks). Sanitizer rebuild succeeds, full rerun time-limited at 35 completed; composite direct PASS, prior unchanged core/test 36/36 sanitizer evidence retained, not a new complete 37/37 run. Clang17 libFuzzer with all 10 core .cpp instrumented + ASan/UBSan, 3 independent seeds, 68 initial fixture files each, 2.2M reported runs, no crash/sanitizer issue; final cov 851/884/877 (not coverage percent). DV-04 local campaign completed; longer/target-specific campaigns optional follow-up. See evidence/local-composite-fuzz-0e8fd72.md and CSV. Private conversation backup dds-cdr-0e8fd72-extended-validation.zip SHA256 9771647c47d217ea3ad395103dd5b63286b93c3cf7743fa11f8cae3f4006228e contains 69 standalone source files, logs and corpora. Next matched baseline performance, residual performance decisions, module baseline and adapter integration, keeping unavailable environment tests separately deferred. No new Actions or external upload, no final product acceptance.

## 2026-12-05: Latest production ABI and fuzz checkpoint (supersedes earlier status where applicable)

| ID | Latest state | Trigger/criteria |
|---|---|---|
| DV-01 | DEFERRED — no MSVC, Windows runtime or Wine | Exact candidate Windows x64 build, applicable full tests, binary replacement at intended product boundary |
| DV-02 | DEFERRED — no native BE CPU, s390x compiler or qemu-s390x | Native BE executable golden/roundtrip, scalar/bulk/Unicode/ABI as applicable; LE-host BE wire not sufficient |
| DV-04 | LOCAL CAMPAIGN PASS — 3.4M libFuzzer iterations across five seeds on current production, both policies and input ownership modes | Further fuzz after source changes or expanded target; retain original logs; no percentage coverage claim |
| DV-05 | DEFERRED — no locally discovered Fast-CDR/Fast DDS/Cyclone DDS C/C++/Python/OpenDDS libraries or IDL generators; pkg-config, ldconfig, Python imports, filesystem paths probed, GitHub DNS failed | Offline pinned SDKs: current source raw and generated mapping tests, >64 KiB, separate real DDS bidirectional transport; Traditional/Modern according to actual mapping support, do not call vendor-specific or C API OMG Traditional/Modern |
| DV-10 | LOCAL TESTS COMPLETE — earlier 64MiB composite and latest matched initial baseline performance; strict overhead and individual regressions retained | Repeat if production changes; actual UMAA/DSS still DV-07 |
| DV-11 | REVIEW PACKAGE READY, independent results PENDING | Owner-approved reviewer results, reproduce each finding; no external submission by assistant |
| DV-12 | ARM64 DEFERRED — no aarch64-linux-gnu-g++ or qemu-aarch64/native host | Native or emulated ARM64 build/tests; portable source branch test on x86 is not ARM64 validation |
| DV-13 | Linux diagnostic ABI swap PASS; Windows/ARM64/native BE and actual product DLL/SO ABI PENDING/DEFERRED | Exact product boundary and compiler/STL/config, existing client binary without rebuild, symbol/layout/behavior verification; require explicit Strict migration where relied on |

DV-06/07/08/09 and 32-bit conditional remain as previously recorded. No new vendor/Windows execution; prior historical evidence only. See evidence/abi-fuzz/20261205/README.md.

## Owner deferral confirmation (2026-12-05)
Proceed without waiting for unavailable vendor/target environments. DV-01/02/05/12 remain DEFERRED, to be replayed on exact then-current candidate when environment is ready. Linux forced portable Release 39/39 is additional source-branch evidence only, not native target validation. Consumer boundary diagnostic 1/1 is not actual product integration. DV-11 review remains pending. See evidence/local-boundary/20261205/README.md.
