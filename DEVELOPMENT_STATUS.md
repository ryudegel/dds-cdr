# Development status / 개발 인수인계
Updated: 2026-12-04. This is a living handoff, not a certification.
## Purpose and constraints
Common CDR engine for ryudegel/dds-xtypes (SMART DDS) and ryudegel/DynamicType (DSS shared-memory dynamic types). C++17, Linux/Windows, offline build, no external dependencies in CDR. Separate .h/.cpp; compile OBJECT library into product DLL/SO using pinned submodule, no extra runtime library. Preserve existing public API/ABI; no-argument DSS serialization remains XCDR1. Direct adapters, no intermediate type-model conversion; cache type plans and prefer contiguous primitive bulk access. OMG DDS-XTypes 1.3 normative verification required, not inferred from another implementation.
## Roadmap (estimated completion, not measured)
1. Stability 95%: transactions, limits, aliasing, fuzz, output publication.
2. OMG conformance 0%: independent normative audit and golden vectors.
3. Performance 30%: microbenchmarks implemented, optimization ongoing.
4. Independent Gemini/Claude review and vendor interoperability 0%.
5. SMART DDS XTypes adapter 0%.
6. DSS DynamicType adapter 0%.
7. Existing DynamicType vs new adapter end-to-end performance 0% (mandatory release gate).
8. Product integration 0%: single app XML/IDL and CRUD, then lock stability/performance, then inter-app UDP.
## Review and stability history
Baseline ba20a73c4020f9d18327fbdd7189b1fb85dd2bdb. Gemini/Claude review identifiers CDR-006/007/010/011/022 prioritized: rollback, RTPS padding, collection work limits, recursion/version, aliasing. Implemented nested read/write transactions, exception rollback, scoped limits, configurable decode budget/depth, alias checks, RTPS payload boundary, XCDR2 version guards, deterministic random and mutation fuzz, strict ASan/UBSan CI. See test_stability.cpp and test_fuzz.cpp. Original reviewer attachments are not copied into this repository; recover them from project conversation if needed.
Key commits: 902747e/0fd39fd transaction state; 2c917f6/6f5bce8 aggregate/collection; 92b9997 encapsulation; c2cb816 limits API; 81aa039 corpus fuzz; 9719c1f mutable budget regression; df26951 independent callback boundary cases; 251b2a8/501894f atomic decode and tests; 807e902/d7ce966 restrict atomic publication to idle top-level and regression test (pending CI verification).
## Verified CI
8d855b1de953b2b6ace9bf0b666259abd9adb8c8: run 47293505646, Linux 10/10, Windows 10/10, sanitizer and baseline compare successful. Latest fixes after this commit are not yet verified. https://github.com/ryudegel/dds-cdr/actions/runs/47293505646
## Verified performance (runner-specific, not product measurements)
Run 47292435686: 2 KiB direct vs combined write Linux 67.75 vs 80.43 ns, Windows 93.26 vs 106.66 ns. Atomic read Linux 54.15 direct vs 100.07 ns, Windows 55.66 vs 133.93 ns. Timer resolution/noise significant.
Run 47292905965: 64 KiB uint64 direct/callback/bulk Linux 48.544/49.695/0.977 us, Windows 140.296/143.363/12.708 us; allocations 14/14/1 Linux, 23/23/1 Windows. Atomic decode one ordinary allocation. Instrumentation affects timings.
Run 47293505646: 1 MiB LE encode/decode Linux 35.756/22.177 us, Windows 270.032/27.044 us; 64 MiB LE Linux 26.723/4.698 ms, Windows 10.236/2.823 ms. BE 64 MiB Linux 38.280/14.324 ms, Windows 33.768/44.044 ms. Only three samples at 64 MiB, not reliable tail statistics. Raw arrays, no headers or adapter. Fresh encode buffer; ordinary allocation counts only.
## Required final product benchmark
Freeze existing DynamicType baseline commit before adapter integration (not yet done). Same machine/compiler/options/types/data and wire version, XCDR1 vs XCDR1, XCDR2 vs XCDR2 where supported. Compare public serialization/deserialization API end-to-end, cold type plan and warm path separately. Include mean/P50/P99/P99.9/max, throughput, allocations, copies, CPU. Minimum goal no regression; proposed 20% improvement and 50% stretch, not validated. Correctness and normative conformance override legacy wire bugs.
Sizes 64 B, 256 B, 1/2/4/16/64/128/256/512 KiB, 1/2/4/8/16/32/64 MiB; extend beyond based on actual UMAA IDL. Analyze actual UMAA bounded/unbounded sequences, nested/complex arrays, maximum serialized size and realistic payloads. UMAA IDL audit not yet done. Default CdrBuffer 64 MiB includes headers, configurable; default collection budget 1 million and depth 128 require review for large legitimate messages. Current large benchmark is raw XCDR2 array only.
## Remaining work / next actions
- Check latest CI; fix failures and rerun. Update this document with verified commit/run.
- Close stability: union_body/selected_union direction-specific transaction/depth behavior; guard misuse and leaked scopes; scalar alias compatibility; improve corpus with actual map key/value and mutable union/struct. Atomic decode is optional, owning non-aliasing staging object, not concurrent atomicity; top-level only. Review adapter publication semantics.
- Reopen original review sources before claiming all defects closed. Normative issues CDR-001/002/003/004/005/008/009/012/015/016/017/019/020/023/024 remain to audit: encapsulation identifiers, bitmask, XCDR1 member lengths and evolution, vendor PID, mutable union, float128, wstring, optional/LC rules, size calculator, map, enum, member IDs, independent golden tests and diagnostics. Do not blindly apply reviewer hypotheses.
- Optimize buffer reuse, allocation and copies, endian bulk, mutable allocations and union passes; measure before/after. Keep rollback and complex callbacks; avoid primitive per-element dispatch. Atomic staging optional.
- DSS product stages: single app first (XML/IDL, UMAA, CRUD up to ~10k per topic, Cond 0-4), then lock crash/performance, then UDP notification (<2 KiB payload, >=2 KiB key and SHM restore; exact threshold semantics to confirm). DDS conversion user verifies.
## Handoff procedure
Read this file and current source, inspect latest commit and Actions, continue actual code changes and regression tests. Commit changes and report verified vs pending results, blockers and assumptions. Update this file at meaningful milestones. Do not claim background monitoring unless configured.

## Union transaction follow-up
Previous head 64414971cb538077917f563fad5045bbb5f0a4d0: Actions run 47294612498 reported success (workflow-level). Added explicit read/write union-body and selected-union transactional APIs; legacy raw helpers retained for compatibility and require caller-owned transaction. Added XCDR1/XCDR2 regression cases for failure, exception and read-depth rejection. New CI pending; stability remains 95% until verified. Adapter call sites must use directional APIs. External callback state is not rolled back by buffer transactions.

## Structured fuzz follow-up
c19dc81: Actions 47295549795 completed successfully at workflow level. Expanded mutation corpus from 8 to 10 kinds, including real uint32/string map pairs and encoded mutable union/struct, both versions and endiannesses. Total deterministic cases: 2 million random + 1 million corpus mutations. New CI pending; these self-generated fixtures are stability tests, not independent normative golden vectors. Stability estimate remains 95% pending remaining guard/alias audit.

## Direction isolation and alias regression
fcc7a99: Actions 47296350602 completed successfully at workflow level. Reject read operations (including zero-length array/byte reads) during write transactions and reject nested read transaction commit during write. Added scalar and array alias regression across both CDR versions and endiannesses. New CI pending. Scoped guards still require lexical LIFO lifetime; arbitrary escaped guard ownership is not supported and remains to document/audit. Stability estimate 95% pending verification.

## Scoped guard commit validation
acca5ff: Actions 47296797519 completed successfully at workflow level. Added origin and transaction depth snapshots to reject commit while nested origin/transaction guards are alive, and reject repeated commit. Added regression cases for both directions. Guard destruction must remain lexical LIFO; arbitrary out-of-order destruction is unsupported. New CI pending; stability estimate 95%. Additional transaction bookkeeping requires performance measurement. Original independent review closure and normative audit remain open.

## Scoped guard regression correction
6a4e704: run 47297025282 failed Linux, Windows and sanitizer; Linux aggregate/size/fuzz aborted (7/10 passed), compare job succeeded. Source inspection identified two XCDR1 writer call sites committing before local ScopedOrigin destruction. End origin scope before commit in write_optional_xcdr1 and write_mutable_member; preserve strict guard validation. New CI pending; no stability closure yet. Legacy DynamicType main observed at dd626f6ca699eb2ee8dffe7ff269cacf1f153063; candidate benchmark baseline, not yet benchmarked.

## Inline read-limit stack optimization
1f311f8: Actions 47297499014 completed successfully at workflow level. Replaced the private read-limit vector with four inline entries and retained overflow vector storage; maximum depth remains 128. No heap allocation for limit pushes at depths 1–4; deeper nesting can allocate. Added tests for 128 levels, overflow reuse, transaction rollback and reload. Public signatures unchanged, but CdrBuffer object layout changes: rebuild consumers. Four entries selected provisionally, not based on UMAA depth profiling. New CI and benchmark measurements pending. Stability 95%, performance 30% pending verification.
