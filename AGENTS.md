# Development continuation / 새 창 개발 재개 지침

Owner decision, 2026-12-05. Read this file FIRST, then DEVELOPMENT_STATUS.md (latest section), REVIEW_GATE.md, PROJECT_SECURITY.md, docs/reviews/REVIEW_PROFILES.md and docs/reviews/TRACKER.md. Verify actual private main HEAD before work.

## Current gate
- dds-cdr phase 1 core feature implementation is substantially complete, **NOT final accepted/released/frozen**. Pinned independent review candidate: f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704. Core not changed by initial adapter commit 5df8137.
- Obtain independent Gemini and Claude reviews before formal phase 1 acceptance. Preserve previous findings, reproduce accepted defects, document rejected/uncertain items, fix and run matched regression/benchmarks; no unsupported claims. User will supply reviewer results. GPT is primary developer, not an independent reviewer.
- Gemini (paid): comprehensive core/standard/wire/negative tests/performance review and actual local execution where available.
- Claude (free): quota-conscious static review, one focused pass of P0 production modules, dependencies and short prompt; at most five high-confidence P0/P1 findings. If needed provide only affected modules for later review. Do not ask for repetitive full reviews, upgrades or paid usage. Explicitly record scope and unreviewed modules. A targeted Claude review is not full-code sign-off; remaining risk must be covered by Gemini/GPT and accepted explicitly at gate.
- Do not make phase 1 release tag or claim production readiness while blocking findings or required independent evidence remain open. Prototype adapter may remain; do not broaden it until core review/triage is complete.

## Cost and privacy
- GitHub Actions free allowance exhausted; no dispatch, rerun, or paid CI without explicit owner approval. All 10 current workflows manual-only; keep [skip ci] on every development commit as defense in depth. Do not change billing budget ($0 per owner). Local Linux x86_64 C++17 build/test preferred; if exact source cannot be retrieved, report unverified work, do not claim test pass.
- No paid cloud, RTI DDS deferred, no extra open-source vendor interop until final integration. Keep all existing tests and evidence. Revalidate affected cases later; no blanket standard/vendor conformance claim.
- PROJECT_SECURITY.md mandatory: work only in approved private ryudegel/dds-cdr; no public/third-party writes or external AI uploads by assistant. Owner controls any external review disclosure. Do not include real product/operational data, credentials, prior reviewer conclusions in blind review packages.

## Existing evidence (not product sign-off)
936 same-schema generated serialization conditions (770 exact, 166 semantic); 42 separate grouped evolution checks; 560 actual directional loopback DDS deliveries (280 each way), as recorded in DEVELOPMENT_STATUS.md. Existing standard CI 47461884020 4/4; not a new run. Known vendor limitations and previous performance residuals remain.
DynamicType baseline dd626f6ca699eb2ee8dffe7ff269cacf1f153063. FINAL adapter prototype 5df8137 not yet full-compiled or integration-tested; public ABI/SHM unchanged.
After core review gate: DynamicType/DSS integration, schema metadata/TypeObject/Assignability, actual UMAA (>64 KiB) and 128 KiB/1 MiB/10 MiB, old-vs-new end-to-end performance (serialize/deserialize separately, allocation/copy/latency/throughput), Linux/Windows and final vendor verification. Preserve C++17/PIMPL, x64 and offline constraints.

## Resume prompt
Read AGENTS.md, DEVELOPMENT_STATUS.md, REVIEW_GATE.md, PROJECT_SECURITY.md and docs/reviews/REVIEW_PROFILES.md; check private main HEAD. Continue from latest recorded gate, no Actions or external uploads, wait for owner-supplied independent review findings before accepting the core. Report actual changes/tests and limitations, update status with each commit.

## Review intake update (2026-12-05)
Claude old-candidate a63ef23 report received; read docs/reviews/claude/a63ef23-2026-12-05-triage.md before making fixes. It does not approve f3ab31e. Keep f3ab31e pinned for Gemini; aggregate findings then implement/retest accepted fixes (notably reusable atomic decode and schema work limits), targeted Claude delta only. Do not repeat full reviews to consume free quota. No new Actions.

## 2026-12-05: Gemini split review packages
Full ZIP analysis blocked on owner's Gemini side. Follow [split review manifest](docs/reviews/GEMINI_SPLIT_f3ab31e.md). Same pinned f3ab31e; four production-only TXT ZIPs covering all 21 production files; five optional test/benchmark-only TXT ZIPs. One upload/chat at a time, static review only; do not claim execution. GPT integrates module reports and cross-module contracts; preserve independent review gate, no Actions or external upload.

## 2026-12-05: Owner clarification — Gemini full review is primary
Owner clarified that Gemini's whole-package analysis was slow, not blocked; splitting is not required. Default to the comprehensive pinned f3ab31e review ZIP: https://github.com/ryudegel/dds-cdr/archive/1816943db6061ab0675925e1ef6402a67ee576cd.zip (snapshot 1816943). Preserve the nine split archives only as optional fallback or focused follow-up. Claude remains quota-conscious targeted review; prior a63ef23 report received, current candidate not yet independently signed off. GPT consolidates findings and validates actual execution evidence. No new Actions, external uploads, or production code changes; independent review gate unchanged. This supersedes the preceding split-first instruction.

## 2026-12-05: Gemini review received, focused fixes and offline validation
Gemini correctly reviewed f3ab31e (29/29 Release, 28/28 sanitizer, 10 independent probes reported, P0 none reproduced, P1 2/P2 5/P3 3). Structured intake and disposition: docs/reviews/gemini/f3ab31e-2026-12-05-intake.md. Combined with Claude older a63ef23. Core fix 023cf43 implements CDR-103, CDR-105 and CDR-101 (prefix SWAR), local actual focused Release/ASan+UBSan PASS on hash-verified subset; 13,595,246 differential UTF-8 cases pass both, 1MiB ASCII validation 12.052x median, no overall performance or full-regression claim. Evidence evidence/review-followup-023cf43.md. CDR-102 compatibility options, CDR-104/106 performance, D-05 policy, CDR-107–110 contracts/coverage pending. Prior pinned f3ab31e remains review baseline; current fixed candidate not yet reviewed. No release freeze. No Actions, paid usage or external transmission. Next continue local focused tests/fixes; keep vendor/RTI deferred, targeted Claude delta only after consolidated fixes.
