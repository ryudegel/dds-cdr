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
