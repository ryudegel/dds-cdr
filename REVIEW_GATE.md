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

Current state (2026-12-04): Gemini review received for pre-fix candidate f0411d27984cb5c337e9979fb23ee135bf547a72; see [review index](docs/reviews/README.md) and [tracker](docs/reviews/TRACKER.md). All findings awaiting independent triage. Claude temporarily deferred due to user usage limits; proceed with Gemini triage and corrections now, but do not waive Claude independent review or same final candidate requirement. No external sign-off. CI success alone is not acceptance.
