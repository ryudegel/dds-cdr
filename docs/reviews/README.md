# Independent reviews / 독립 코드 리뷰 보관

| 검토 | 기준 소스 SHA | 접수일 | 보고서 | 상태 |
|---|---|---|---|---|
| Gemini | [f0411d2](https://github.com/ryudegel/dds-cdr/commit/f0411d27984cb5c337e9979fb23ee135bf547a72) | 2026-12-04 | [보고서](gemini/f0411d2-2026-12-04.md) | 접수 |
| Gemini 재리뷰 | [9141761](https://github.com/ryudegel/dds-cdr/commit/914176107bc616c0656f5723b5d78a33bb1d09aa) | 2026-12-04 | [보고서](gemini/9141761-2026-12-04-rereview.md) | 해결 7 / 부분 5 / 미해결 2 |
| Codex | [9141761](https://github.com/ryudegel/dds-cdr/commit/914176107bc616c0656f5723b5d78a33bb1d09aa) | 2026-12-04 | [보고서](codex/dds-cdr-review-9141761.ko.md) | 접수 (P1 2, P2 2, 추가 관찰 1) |
| Claude | 미정 (독립 검토용 후보 SHA 명시 예정) | — | 미접수 | 사용 한도 해제 후 진행 |

- [결함 추적표](TRACKER.md)
- [릴리스 게이트](../../REVIEW_GATE.md)
- [리뷰 요청서](../REVIEW_REQUEST.ko.md)

원본 보고서 내용은 변경하지 않고 별도 SHA/날짜별 파일을 추가한다. 이번 Gemini 보고서는 사용자가 채팅으로 제공한 본문을 저장한 것으로, 인라인 코드 Markdown 표기만 일반 텍스트로 정리했다. 리뷰어의 시험 결과는 리뷰어가 보고한 수치이며, 이 저장소에서 독립적으로 실행한 결과와 구분한다. 별도 재현 소스와 CSV 파일이 제공되면 원본을 함께 추가하고 출처를 명시한다.

리뷰별 원래 ID 유지. 다른 리뷰의 ID가 겹치면 reviewer/SHA를 함께 키로 사용. 중복 결함은 연결하되 원본 삭제 금지. 각 수정 SHA/테스트/CI와 재리뷰 결과는 TRACKER.md에 기록한다. Claude는 현재 사용 한도로 연기되었으며 최종 독립 리뷰 게이트는 완화하지 않는다. 최종 후보는 양쪽 리뷰어에게 동일한 SHA로 제공한다.

Codex 리뷰는 사용자 제공 Markdown 본문을 별도로 보관한다. 원격 main 기준 9141761 검토. Codex 로컬의 미푸시 커밋 존재 여부/내용은 확인하지 못했다. Codex 사용 한도 때문에 원격 소스에 대한 변경을 이 접수 커밋에서는 수행하지 않는다.

- [비공개 사전 리뷰 준비 체크리스트](PRE_REVIEW.md) — pending candidate, no external submission.
- [a63ef23 bulk raw evidence](evidence/a63ef23-bulk-47342027181.csv) / [single-pass raw evidence](evidence/a63ef23-single-pass-47342027181.csv), private CI log extraction, not a final candidate.

- [Pinned review evidence](REVIEW_EVIDENCE.txt): a63ef23, private only; [rejected b5340e2 raw measurements](evidence/b5340e2-bulk-47342374940.csv).

- [Reviewer-specific scope and packaging](REVIEW_PROFILES.md): Gemini comprehensive; Claude source-only static review.

- [Gemini a63ef23 re-review (2026-12-04), structured intake](gemini/a63ef23-2026-12-04-rereview.md): 12 findings (P1 3 / P2 6 / P3 3), user-supplied, not verbatim; no probe attachment.

## 2026-12-05 — current review candidate and quota-conscious review
Original source SHA: f3ab31ef81dc86513ce0d9da9c8d8fd88d51b704. This is a review candidate, not a release acceptance or freeze. Core source unchanged in adapter prototype and policy commits.
- Gemini: [private ZIP](https://github.com/ryudegel/dds-cdr/archive/1816943db6061ab0675925e1ef6402a67ee576cd.zip), snapshot 1816943db6061ab0675925e1ef6402a67ee576cd, branch review/gemini-f3ab31e. 63 original core/build/standalone test and benchmark blobs, including 21 production blobs, plus Korean request and manifest. Optional Fast-CDR test source included but no execution requested. Prior reviewer conclusions, conformance audit, benchmark results and CI logs deliberately excluded from the initial blind pass; provide evidence later for cross-check.
- Claude free: [single TXT](https://github.com/ryudegel/dds-cdr/blob/5c644cfd49190e8837e86d5dcf94239a9b8b9405/CLAUDE_REVIEW.txt), [private ZIP](https://github.com/ryudegel/dds-cdr/archive/5c644cfd49190e8837e86d5dcf94239a9b8b9405.zip), snapshot 5c644cfd49190e8837e86d5dcf94239a9b8b9405, branch review/claude-f3ab31e. 5 P0-focused implementations (buffer, storage, aggregate, mutable union, encapsulation), 8 related headers, compact prompt and manifest. TXT contains prompt and all 13 selected source files; max five high-impact P0/P1 findings, static-only. No build/test or whole-code claim. Other core implementations are excluded to conserve quota, reviewed by Gemini/GPT, and may be supplied to Claude only as narrowly scoped follow-up if necessary. This scope supersedes older full-source Claude package guidance; no automatic waiver of independent gate or release blockers.
- Both snapshots were constructed directly from original blob IDs; all 63 Gemini and 13 Claude original blobs checked equal against pinned source tree. Snapshot commits are private curated archives (not new core revisions); no .git history in ZIP. User controls external disclosure per PROJECT_SECURITY.md; assistant does not upload to Gemini or Claude. Archive download requires authenticated GitHub access; binary ZIP not fetched in assistant environment.
- Reports not yet received. Archive results under docs/reviews/<reviewer>/ with original candidate SHA, maintain TRACKER.md, reproduce and resolve P0/P1, re-review affected parts, record remaining risks and gate decision. No new Actions, all ten workflows manual-only; local x64 preferred, defer vendor and RTI. Final product integration/performance gates unchanged.

- [Claude a63ef23 independent review intake and latest triage](claude/a63ef23-2026-12-05-triage.md): owner supplied 2026-12-05; P0 none reproduced, P1 2/P2 6/P3 6; reviewer reported 28/28 Release and ASan/UBSan on old SHA. Current candidate not yet reviewed by Claude.

## 2026-12-05: Gemini split review packages
Full ZIP analysis blocked on owner's Gemini side. Follow [split review manifest](GEMINI_SPLIT_f3ab31e.md). Same pinned f3ab31e; four production-only TXT ZIPs covering all 21 production files; five optional test/benchmark-only TXT ZIPs. One upload/chat at a time, static review only; do not claim execution. GPT integrates module reports and cross-module contracts; preserve independent review gate, no Actions or external upload.

## 2026-12-05: Owner clarification — Gemini full review is primary
Owner clarified that Gemini's whole-package analysis was slow, not blocked; splitting is not required. Default to the comprehensive pinned f3ab31e review ZIP: https://github.com/ryudegel/dds-cdr/archive/1816943db6061ab0675925e1ef6402a67ee576cd.zip (snapshot 1816943). Preserve the nine split archives only as optional fallback or focused follow-up. Claude remains quota-conscious targeted review; prior a63ef23 report received, current candidate not yet independently signed off. GPT consolidates findings and validates actual execution evidence. No new Actions, external uploads, or production code changes; independent review gate unchanged. This supersedes the preceding split-first instruction.

## 2026-12-05: Gemini review received, focused fixes and offline validation
Gemini correctly reviewed f3ab31e (29/29 Release, 28/28 sanitizer, 10 independent probes reported, P0 none reproduced, P1 2/P2 5/P3 3). Structured intake and disposition: docs/reviews/gemini/f3ab31e-2026-12-05-intake.md. Combined with Claude older a63ef23. Core fix 023cf43 implements CDR-103, CDR-105 and CDR-101 (prefix SWAR), local actual focused Release/ASan+UBSan PASS on hash-verified subset; 13,595,246 differential UTF-8 cases pass both, 1MiB ASCII validation 12.052x median, no overall performance or full-regression claim. Evidence evidence/review-followup-023cf43.md. CDR-102 compatibility options, CDR-104/106 performance, D-05 policy, CDR-107–110 contracts/coverage pending. Prior pinned f3ab31e remains review baseline; current fixed candidate not yet reviewed. No release freeze. No Actions, paid usage or external transmission. Next continue local focused tests/fixes; keep vendor/RTI deferred, targeted Claude delta only after consolidated fixes.

## 2026-12-05: Gemini final independent rereview received (GO, local scope)

Original report byte-exact archived at docs/reviews/gemini/b570d44-final-rereview.ko.md (30506 bytes, SHA256 0168fb85f1e1475550dcfb8e489a1452556f20665f17268f84966e94b786c399, Git blob b5979e27283543930dd5189a28fed7b018ea6910). Detailed triage and evidence qualifications: docs/reviews/gemini/b570d44-final-intake.md. Reviewed b570d44, 72/72 standalone local and current remote manifest match b9764a070ab3d281a68ccc074c88f57e92d522f4. Reviewer GO local module, no new P0/P1/P2, three P3 observations. R26-02/04/05/07/08 CLOSED, R26-03 rejection evidence accepted; R26-01 adapter Strict enforcement and R26-06 native target/UTF8 performance remain PARTIAL. Reviewer static only, no independent test execution. P3 R26D-01 optional SWAR rescan optimization deferred to native target timing; R26D-02 correlated fuzzer flags and missing option combinations confirmed by source/flag enumeration, defer harness expansion; R26D-03 MSVC Debug allocation proxy hypothesis unverified, add native Debug test gate. No production change, new test execution, Actions, or final release tag. Retain locally verified pinned candidate. Formal same-candidate Claude review remains pending; no false dual-review approval or freeze. Existing owner no-wait policy permits preparatory work and prototype integration; full Korean annotations/manual after formal development-completion gate. 
Blind focused Claude_Review_b570d44.txt prepared and seven embedded source files verified, 60357 bytes SHA256 78b11d7c6659670f1015fa57bb32db0aedfa4fcf567df3cdb48643302b77e9c7, static P0/P1 max five findings, no external transmission. Attachment only; not a full-repo review. NEXT receive Claude when feasible, triage and decide final local gate; meanwhile documentation inventory/outline or DSS prototype can proceed without waiting. Existing environment and product gates and original evidence transfer backlog remain outstanding. 
