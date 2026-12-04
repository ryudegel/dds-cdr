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
