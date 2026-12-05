# Independent review profiles

Owner preference (2026-12-04): prepare two distinct review packages and copy-ready Korean prompts for each future pinned source SHA. Both reviewers must see byte-identical production source and must review independently, without the other reviewer's conclusions.

| Profile | Package | Request |
|---|---|---|
| Gemini | include/, src/, tests/, CMakeLists.txt, relevant architecture/conformance notes, CI evidence and benchmark CSV | Detailed normative review, build/test where possible, golden wire, fuzz, vendor interop and performance |
| Claude (free quota) | include/ and src/ only, plus a short review prompt; no tests, benchmark CSV, CI logs, build files or long documentation | Static code review, OMG standard conformance, memory safety and transactional correctness; prioritize P0/P1, at most five key findings; no build/test/benchmark execution requested |

Claude may mark tests and exact standard references unverified; Gemini and internal CI provide execution evidence. This is an explicit difference in review scope, not a waiver of independent review, release blockers, or product-level validation. If a subsequent Claude review needs more context, provide only narrowly relevant code on owner approval. Use separate private curated snapshots, verify original blob SHAs, do not include .git history, credentials, previous review conclusions or actual operational data. No upload, reviewer invitation, external transmission or public publication by the assistant.

Current source: a63ef2346fe0d774dcf7bf5a6c9da665b7915463
Gemini full package: 55ebe662af2f3a68b6aa51e250565e71f6fac357
Claude source-only package: 98756e46bab0555c8adbd595e62b74177e8ee87a

## 2026-12-05 — current review candidate and quota-conscious review
Original source SHA: f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704. This is a review candidate, not a release acceptance or freeze. Core source unchanged in adapter prototype and policy commits.
- Gemini: [private ZIP](https://github.com/ryudegel/dds-cdr/archive/1816943db6061ab0675925e1ef6402a67ee576cd.zip), snapshot 1816943db6061ab0675925e1ef6402a67ee576cd, branch review/gemini-f3ab31e. 63 original core/build/standalone test and benchmark blobs, including 21 production blobs, plus Korean request and manifest. Optional Fast-CDR test source included but no execution requested. Prior reviewer conclusions, conformance audit, benchmark results and CI logs deliberately excluded from the initial blind pass; provide evidence later for cross-check.
- Claude free: [single TXT](https://github.com/ryudegel/dds-cdr/blob/5c644cfd49190e8837e86d5dcf94239a9b8b9405/CLAUDE_REVIEW.txt), [private ZIP](https://github.com/ryudegel/dds-cdr/archive/5c644cfd49190e8837e86d5dcf94239a9b8b9405.zip), snapshot 5c644cfd49190e8837e86d5dcf94239a9b8b9405, branch review/claude-f3ab31e. 5 P0-focused implementations (buffer, storage, aggregate, mutable union, encapsulation), 8 related headers, compact prompt and manifest. TXT contains prompt and all 13 selected source files; max five high-impact P0/P1 findings, static-only. No build/test or whole-code claim. Other core implementations are excluded to conserve quota, reviewed by Gemini/GPT, and may be supplied to Claude only as narrowly scoped follow-up if necessary. This scope supersedes older full-source Claude package guidance; no automatic waiver of independent gate or release blockers.
- Both snapshots were constructed directly from original blob IDs; all 63 Gemini and 13 Claude original blobs checked equal against pinned source tree. Snapshot commits are private curated archives (not new core revisions); no .git history in ZIP. User controls external disclosure per PROJECT_SECURITY.md; assistant does not upload to Gemini or Claude. Archive download requires authenticated GitHub access; binary ZIP not fetched in assistant environment.
- Reports not yet received. Archive results under docs/reviews/<reviewer>/ with original candidate SHA, maintain TRACKER.md, reproduce and resolve P0/P1, re-review affected parts, record remaining risks and gate decision. No new Actions, all ten workflows manual-only; local x64 preferred, defer vendor and RTI. Final product integration/performance gates unchanged.

## 2026-12-05: Gemini split review packages
Full ZIP analysis blocked on owner's Gemini side. Follow [split review manifest](GEMINI_SPLIT_f3ab31e.md). Same pinned f3ab31e; four production-only TXT ZIPs covering all 21 production files; five optional test/benchmark-only TXT ZIPs. One upload/chat at a time, static review only; do not claim execution. GPT integrates module reports and cross-module contracts; preserve independent review gate, no Actions or external upload.
