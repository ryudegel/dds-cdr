# Independent review and release gate

The common CDR engine must not be declared complete or frozen until independent Gemini and Claude reviews of the same pinned candidate have been received, triaged against the normative specification and reproduced where applicable. GPT self-review is not a substitute. No review result is fabricated; the user supplies external review responses when direct reviewer access is unavailable.

## Candidate package
Pin the full Git SHA, source and tests, architecture, conformance audit, build instructions, CI run IDs and raw benchmark results. Provide identical material to both reviewers without the other's conclusions. Include the original unresolved review identifiers. Do not select a final candidate while known release-blocking defects are open.

## Review request
Inspect every public entry point and cross-module contract for:
- Classic CDR (raw and encapsulated), XCDR1 and XCDR2: alignment/origin, all header forms, member sizes and flags, scalar/collections, optional/union, evolution and size parity. Cite exact DDS-XTypes 1.3 clause/table/rule, distinguish ambiguity or later revisions from violations.
- Bounds, integer overflow, aliasing and object lifetime, untrusted data, nested guards, exception safety, output publication and rollback; include 32-bit and opposite endian assumptions.
- Direct owned/borrowed input, output ownership transfer, lifetime contracts, capacity reuse, primitive bulk path, callback and budget costs; identify actual copies/allocations, not speculative speedup.
- Module responsibilities, API/ABI stability, dependency direction and regressions; avoid duplicate encoding engines.
- Missing independent golden vectors, negative tests, fuzz coverage, Linux/Windows builds and reproducible performance evidence including large sequences and actual UMAA where available.
- Legacy DSS compatibility and adapter responsibilities; do not assume PLAIN_CDR implies every legacy schema convention is normative.

For each finding report severity (P0–P3), file/function/line at pinned SHA, violated contract or standard, minimum reproducible case or golden bytes, expected/actual behavior, narrowly scoped proposed fix, regression test and confidence. Distinguish confirmed bugs, design risks, performance hypotheses, and informational notes.

## Acceptance
1. Same pinned candidate reviewed independently by both reviewers.
2. Record each finding and disposition with evidence, including rejected findings.
3. Reproduce and resolve all accepted release-blocking defects; rerun all CI jobs and matched benchmarks.
4. Both reviewers receive the corrected SHA and re-review their findings; record remaining risks.
5. Independent vendor wire evidence and normative audit closure for the declared supported profile, or explicitly limit the support claim. No claim of full conformance without evidence.
6. Freeze the CDR module interfaces only after gate acceptance. DSS/XTypes prototype integration may run earlier, but final product release additionally requires legacy API/ABI and wire compatibility, existing DynamicType no-regression measurements, and real UMAA >64 KiB data tests.

Current state (2026-12-04): Gemini initial review of f0411d2 and re-review of 9141761 received; seven original findings resolved, five partial, two unresolved; Codex review of 9141761 received. See [review index](docs/reviews/README.md) and [tracker](docs/reviews/TRACKER.md). Claude temporarily deferred due to user usage limits. No final sign-off; CI success alone is not acceptance.

Vendor gate: optional actual Fast-CDR 2.3.2 test (C01) added in .github/workflows/fastcdr-interop.yml. CI result must be captured against the candidate SHA before accepting counted map interop. Raw codec exchange alone is not network DDS interoperability. Other product/reviewer gates unchanged.

Confidentiality gate: follow [PROJECT_SECURITY.md](PROJECT_SECURITY.md). External review packages must not be transmitted to external reviewers/services by the assistant without explicit user authorization under the confidentiality requirements. Independent review remains a gate, not a permission to disclose. Fast-CDR result 47328447150 verified COUNTED map on c6a9fd6; future pinned vendor rechecks are manually initiated in the private repo. No product sign-off from this raw codec test.

Pre-release independent review snapshot prepared: a63ef2346fe0d774dcf7bf5a6c9da665b7915463, CI 47342027181 success. The rejected b5340e2 experiment was restored to a63ef23 code. See docs/reviews/PRE_REVIEW.md and REVIEW_EVIDENCE.txt. This enables independent investigation of known residual performance questions; it does not select or approve a final release candidate, waive F06/R02, or authorize disclosure.

## Reviewer-specific scope
Follow [REVIEW_PROFILES.md](docs/reviews/REVIEW_PROFILES.md): same source SHA, different evidence packages. Gemini performs comprehensive review and execution; Claude performs quota-conscious static review of production sources only. The previous identical-package wording is superseded by identical production source, not identical supporting material. All release gates remain.

## 2026-12-05 — current review candidate and quota-conscious review
Original source SHA: f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704. This is a review candidate, not a release acceptance or freeze. Core source unchanged in adapter prototype and policy commits.
- Gemini: [private ZIP](https://github.com/ryudegel/dds-cdr/archive/1816943db6061ab0675925e1ef6402a67ee576cd.zip), snapshot 1816943db6061ab0675925e1ef6402a67ee576cd, branch review/gemini-f3ab31e. 63 original core/build/standalone test and benchmark blobs, including 21 production blobs, plus Korean request and manifest. Optional Fast-CDR test source included but no execution requested. Prior reviewer conclusions, conformance audit, benchmark results and CI logs deliberately excluded from the initial blind pass; provide evidence later for cross-check.
- Claude free: [single TXT](https://github.com/ryudegel/dds-cdr/blob/5c644cfd49190e8837e86d5dcf94239a9b8b9405/CLAUDE_REVIEW.txt), [private ZIP](https://github.com/ryudegel/dds-cdr/archive/5c644cfd49190e8837e86d5dcf94239a9b8b9405.zip), snapshot 5c644cfd49190e8837e86d5dcf94239a9b8b9405, branch review/claude-f3ab31e. 5 P0-focused implementations (buffer, storage, aggregate, mutable union, encapsulation), 8 related headers, compact prompt and manifest. TXT contains prompt and all 13 selected source files; max five high-impact P0/P1 findings, static-only. No build/test or whole-code claim. Other core implementations are excluded to conserve quota, reviewed by Gemini/GPT, and may be supplied to Claude only as narrowly scoped follow-up if necessary. This scope supersedes older full-source Claude package guidance; no automatic waiver of independent gate or release blockers.
- Both snapshots were constructed directly from original blob IDs; all 63 Gemini and 13 Claude original blobs checked equal against pinned source tree. Snapshot commits are private curated archives (not new core revisions); no .git history in ZIP. User controls external disclosure per PROJECT_SECURITY.md; assistant does not upload to Gemini or Claude. Archive download requires authenticated GitHub access; binary ZIP not fetched in assistant environment.
- Reports not yet received. Archive results under docs/reviews/<reviewer>/ with original candidate SHA, maintain TRACKER.md, reproduce and resolve P0/P1, re-review affected parts, record remaining risks and gate decision. No new Actions, all ten workflows manual-only; local x64 preferred, defer vendor and RTI. Final product integration/performance gates unchanged.

## 2026-12-05 — Owner decision: execute feasible tests; defer only unavailable tests

The owner clarified that all tests executable in the available environment may and should be performed. Defer only tests that cannot actually be executed because of missing environment, tools, SDKs, hardware or integration dependencies, or that require owner approval (paid CI/cloud or previously deferred RTI). Do not automatically defer an entire category if a feasible subset exists. Modular decomposition is intended to permit development and conditional module baselines while environment-dependent validation remains outstanding.

- Distinguish module feature completion, locally validated module/interface baseline, and final integrated product acceptance. Missing external validation does not by itself block independent module development. Never mark unavailable tests PASS; never hide a known reproduced correctness/security failure as deferred.
- Run feasible Linux x64 full CMake Release/ASan/UBSan regression, deterministic and coverage-guided fuzzing, synthetic large payloads, golden vectors, performance comparisons, and any available offline vendor tests. Probe actual tooling/SDK availability before assigning DEFERRED. Do not initiate Actions, paid resources, external disclosure or RTI testing without explicit approval.
- Record each unavailable test, reason, applicable target, required environment, trigger and acceptance criteria in docs/reviews/DEFERRED_VALIDATION.md. Revisit when environment becomes available and at integration/final release. Existing evidence remains bound to its exact SHA and scope; do not equate synthetic tests with actual product/peer tests.
- Current core evidence at 33f658e: Linux x64 Release and ASan/UBSan CTest 36/36 each, 32 functional tests, deterministic 3M iterations + 99,503 member mutations, 64 MiB primitive payload, 11 Release benchmark smoke runs. Clang 17/libFuzzer/ASan/UBSan trivial 10-run toolchain smoke completed locally (linker emitted an eh_frame_hdr diagnostic); this is not a dds-cdr coverage-guided test. Full coverage-guided harness is a feasible next test, not a blanket deferral. No new core test result or code change in this policy commit.
- Continue feasible D-05 composite payload and schema budget tests, matched baseline performance, remaining review findings, and module integration. Gemini full review, Claude targeted delta only; no redundant whole-Claude review. Final Windows/vendor/UMAA/DSS gates remain applicable, not waived.

## 2026-12-05: Owner post-phase-1 documentation requirement
After the independent dds-cdr module is judged development-complete (not after SMART DDS product replacement), perform detailed Korean function-level and line-level source annotations and create a Korean developer/user manual. See docs/PHASE1_DOCUMENTATION_PLAN.md for coverage, contracts, offline usage examples and post-comment regression checks. Status PENDING until core completion; this policy update does not start commenting or manual writing, change code, or claim new validation. Keep existing standard-first core scope and no-Actions policy.

## 2026-12-05 — Owner decision to proceed while target environments are built

Vendor SDK/Windows/ARM64/native BE execution is deferred until the relevant environment is available. Continue feasible module and consumer-owned adapter development without waiting. Maintain pinned local candidate, explicit deferred register and targeted regression; do not treat deferral as PASS. If a vendor problem emerges, isolate it to the responsible adapter or generic codec as appropriate; do not force vendor quirks into default normative core. Cross-module and affected peer regression required even for narrow changes. No change to final independent-review, correctness, interoperability or product acceptance gates. Claude quota must not block ongoing development; Gemini results can be triaged when received. No external reviewer submission, Actions or paid resources without approval.
