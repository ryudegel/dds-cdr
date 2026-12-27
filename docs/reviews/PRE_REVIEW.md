# Private pre-review preparation — 2026-12-04

**INTERNAL ONLY. Not a release freeze or an authorization to transmit.**
No external reviewer has received this package.

## Source and evidence

- Last measured source: `a63ef2346fe0d774dcf7bf5a6c9da665b7915463`, CI 47342027181. All four jobs reported success individually at collection time (workflow aggregate status still in_progress). Raw bulk and single-pass CSV extracted from compare job 145072040057; 3456 bulk data rows, 72 single-pass rows. Source is pinned, not interchangeable with later code.
- Current proposed source: `b5340e294645b895c9725260f54f9b262e435ef1`, CI 47342374940. At preparation time Linux release succeeded; Windows, sanitizer and compare pending. **Do not distribute or label this as the final review candidate yet.** Evaluate small swapped-path experiment against a63ef23 and b6503d7; revert if not supported by evidence.
- Prior fully completed CI f2e0b6a / 47341711028: Linux GCC 15.2.0 32/32, Windows MSVC 19.52.37029.0 32/32, Linux ASan/UBSan 29/29 and compare success. Both release logs report 99,503 new nonempty mutation decode cases out of 100,000 generated attempts, plus original 3,000,000 random/seed mutation iterations. These are deterministic regression/fuzz tests, not coverage proof.
- Previous actual vendor evidence: c6a9fd6 / 47328447150: pinned Fast-CDR 2.3.2, 16 raw counted-map conditions per OS, both directions, exact bytes and consumption; maximum 131105-byte XCDR2 wire sample. Not a current-candidate vendor recheck. No DDS network test.

## Pre-review decisions and unresolved items

- F06/R02: latest longer-batch a63ef23 comparison against b6503d7 shows 128B BE reused write worst +8.42% time (7/16 >5%); 8MiB LE fresh write worst +9.56% (1/16 >5%). 128KiB fresh BE sequence worst +0.57%, all 8MiB fresh BE sequence conditions faster by 7.72–18.26%. Reused 8MiB sequence range LE 45.39–52.10%, BE 43.56–50.38% shorter. No universal no-regression claim. CI shared runner timing remains variable. Actual DynamicType product performance gate still open. No new threshold accepted as release policy.
- R03/C05: strict default preserved, explicit RTPS compatible receive. Peer packet evidence open.
- R04/C03: transaction/read-limit depth is not schema depth; internal DHEADER depth corrected, adapter schema limits remain.
- R05: compact/single-pass/reused-length writers and collection checks tested; schema-selected LC/profile/member ID required. Zero-byte counted elements permitted with decode work budget; writer callbacks and caller bound remain trusted inputs.
- Direct output alias guards and typed string/vector backing checks implemented. Generic atomic destination indirect ownership and callback external state/patch/origin discipline are explicit contracts, not automatic guarantees.
- Unicode edge policy, XCDR1 extension policy, XCDR1 evolution/optional semantics, current-candidate vendor tests and true 32-bit/native BE execution remain independent review targets.
- Final review/approval, actual UMAA IDL, DSS compatibility, DynamicType performance and DDS application integration are not completed.

## Offline packaging procedure

Once a candidate source SHA has been selected and its CI evidence captured, use the same local source snapshot for both reviewers. Include only CMakeLists.txt, include/, src/, tests/, ARCHITECTURE.md, CONFORMANCE_XTYPES_1_3.md, a neutral review request and the corresponding evidence file/CSV. Exclude .git, credentials, actual operational data, prior reviewer reports and unrelated repository contents. Do not expose another reviewer's conclusions before independent review. Inspect all files locally; user must explicitly approve any external transfer under PROJECT_SECURITY.md. No automatic upload, repository invitation, public link, or reviewer notification.

This document is a preparation checklist; final pinned candidate selection must be recorded separately after pending CI and performance disposition. Do not relax REVIEW_GATE.md.

## Candidate disposition (latest; supersedes pending notes above)

- a63ef23 CI 47342027181 completed successfully, all four jobs. b5340e2 CI 47342374940 also completed successfully. However the new early small-swapped branch did not improve its target vs a63ef23 (128B reused BE median time +0.02%, worst +3.38%; all 16 cases >5% slower vs b6503d7, worst +12.44%). It is not justified as a new optimization. Restore exact a63ef23 CdrBuffer.cpp and CI configuration; retain all safety fixes, tests and archived evidence. No release gate waived.
- **Pinned independent-review source candidate: a63ef2346fe0d774dcf7bf5a6c9da665b7915463.** Use this fully CI-tested code revision for the first independent review, not the subsequent rejected experiment. Updated conformance matrix, neutral request and evidence are private companion documents from later documentation commits. This is a pre-release review candidate with explicit open performance/adapter/portability/vendor issues, not the final accepted/frozen release candidate defined by REVIEW_GATE.md. The user must decide any remaining performance policy; no blanket no-regression claim.
- No external transfer, invitation, reviewer submission or publication has been performed. The package is prepared for owner inspection only. Actual external transmission requires separate explicit authorization.
