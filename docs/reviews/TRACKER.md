# 독립 리뷰 결함 관리 / review tracker

기준: f0411d27984cb5c337e9979fb23ee135bf547a72. 최초 접수: 2026-12-04.

Gemini가 보고한 F01~F14는 리뷰어 분류이며 GPT 독립 확인 전이다. R01~R05는 별도 위험/개선 그룹이다. 원문 보존 파일은 접수 후 편집하지 않고, 수정 결과는 이 문서에 추가한다.

| ID | 리뷰어 우선순위 | 모듈 | 요약 | 검증 계획 | 상태 | 수정 SHA | 시험/CI | 재리뷰 |
|---|---|---|---|---|---|---|---|---|
| CDR-F01 | P0 | Encapsulation / CdrBuffer | payload_end 경계 확장 | 경계 단조 축소, F09와 함께 롤백 검토 | CLOSED | 7189ee0 | CI 47311490632 (frame boundary) | Gemini 9141761: resolved |
| CDR-F02 | P0 | Aggregate / MutableUnionReader | XCDR1 APPENDABLE 진화 및 padding | 타입 인지 정책과 strict 기본 유지 여부 검토 | VERIFIED | 44db2fa | CI 47320811911 + 47328447103 | Gemini 9141761: partial |
| CDR-F03 | P0 | MutableUnionReader | 선택 브랜치 생략 | 타입 할당 가능성 및 기본값 정책 검토 | CLOSED | 9cb0e9e | Strict default; opt-in only after sender schema establishes absence; cdr_review_evolution | Gemini 9141761: resolved |
| CDR-F04 | P1 | Xcdr1Codec | PID_IGNORE budget 우회 | 스킵 과금 및 rollback | VERIFIED | 44db2fa | CI 47320811911 + 47328447103 | Gemini 9141761: partial |
| CDR-F05 | P1 | Xcdr1Codec | 확장/예약 PID 처리 | Table 34와 extended flag 규칙 검증 | VERIFIED | e694fe5 | CI 47323012124; extensions | Gemini 9141761: unresolved |
| CDR-F06 | P1 | CdrBuffer bulk | padding 및 BE zero-init | 예외 안전성 유지, 동일 조건 측정 | PARTIAL | 03aef68 + a63ef23; b5340e2 experiment | CI 47342027181 compare: residual 128B BE reused and isolated 8MiB LE fresh regression; new candidate pending | Gemini 9141761: partial |
| CDR-F07 | P1 | CdrBuffer endian | uint32 swap 병목 | 이식성 유지, 전후 벤치마크 | CLOSED | 9cb0e9e | Paired uint32 swap and odd-tail golden test; 8 MiB XCDR2 BE read 0.807 -> 0.493 ms, write 0.891 -> 0.833 ms | Gemini 9141761: resolved |
| CDR-F08 | P1 | ValueCodec | Float128 배열 표현 및 alias | 별도 MSB-first API, raw array 계약 검토 | VERIFIED | 220fd6d | cdr_float128_array; CI 47322123137 | Gemini 9141761: partial |
| CDR-F09 | P1 | Encapsulation / Transaction | atomic decode와 header 충돌 | F01과 함께 payload_end snapshot | CLOSED | 7189ee0 | CI 47311490632 (framed decode and rollback) | Gemini 9141761: resolved |
| CDR-F10 | P1 | ValueCodec | wstring BOM/NUL | 종료 NUL과 문자열 내부 문자 규칙 구분 | VERIFIED | 06679cc | CI 47323207952; Unicode | Gemini 9141761: unresolved |
| CDR-F11 | P1 | AggregateCodec | XCDR1 optional MU | 표준 검증 후 additive API | CLOSED | 9cb0e9e | Additive explicit XCDR1 optional MU; short and long LE/BE headers verified locally | Gemini 9141761: resolved |
| CDR-F12 | P2 | SizeCalculator | RTPS padding/sentinel 크기 | 독립 byte parity | CLOSED | 9cb0e9e | RTPS final alignment, sentinel, enum/bitmask widths and XCDR2 presence; cdr_size | Gemini 9141761: resolved |
| CDR-F13 | P2 | MutableUnionReader | MU 검사 전 callback | F03과 함께 조기 검사 | CLOSED | 9cb0e9e | Multiple non-discriminator MU entries rejected before callbacks; cdr_review_evolution | Gemini 9141761: resolved |
| CDR-F14 | P3 | Tests / CMake | fuzz 경고 및 warning policy | 전체 시험 타깃 strict build | VERIFIED | d73b783 + e5dc0e3 + 030df13 | full strict CI 47327618672 | Gemini 9141761: partial |
| CDR-R01 | P1 | AggregateCodec | mutable hash allocation | 할당 수 및 처리시간 실측 | VERIFIED | b6503d7 | CI 47324307976; 40/40 synthetic conditions 27.0–54.5% lower read time | — |
| CDR-R02 | P2 | ValueCodec | sequence 할당/정렬 사전 검사 | 범위 검사와 재사용 정책 분리 | PARTIAL | 15bdb33 + 9b6441f + c8d7f76 + a63ef23 | CI 47342027181 compare: 128KiB fresh BE worst +0.57%, 8MiB fresh BE all improved; final candidate pending | — |
| CDR-R03 | P2 | Encapsulation | RTPS reserved option bits | 표준 및 벤더 패킷 검증 | VERIFIED | 8bec7bf | CI 47330470980; strict/default + explicit compatible receive; peer capture open | — |
| CDR-R04 | P2 | CdrBuffer | depth 의미 | 계약 문서화/스키마 깊이 구분 | PARTIAL | — | cdr_depth_contract; CI 47327618672; adapter schema depth remains | — |
| CDR-R05 | P2–P3 | Aggregate/Collection/Headers/Buffer | LC4, array bound, zero-byte loops, reserved IDs, scalar/alias | 각 하위 항목 별도 판정 | PARTIAL | ff17562 + 046c482 + 43de84f + 1f18b02 + fafc2db + 3de55ad + f2e0b6a | Engine regressions passed; schema Member ID / LC selection, write budget and generic indirect alias contracts remain | — |

## 상태 정의

- RECEIVED: 보고 접수, 독립 재현/표준 확인 전.
- CONFIRMED: 독립 재현 및 계약/표준 근거 확보.
- PARTIAL / DISPUTED: 일부만 타당하거나 제안 수정이 위험; 근거 기록.
- FIXED: 코드 및 회귀시험 반영, 수정 SHA 기록.
- VERIFIED: 해당 SHA의 CI/독립 시험 및 필요 성능 검증 성공.
- CLOSED: 해당 리뷰 재검토와 승인/근거 완료.
- DEFERRED / REJECTED: 연기 또는 기각 사유 및 대체 검증 기록; 릴리스 차단 여부 명시.

## 독립 검증 및 수정 순서 (초안)

1. F01/F09 경계·transaction 계약 (공통 영향 검토), F04 반복 예산.
2. F02/F03/F13 evolution 및 union semantics. 무조건 잔여 바이트 허용 또는 누락 branch 허용 금지; writer/reader schema 정책 및 malformed 입력과 구분.
3. F05/F10/F11 표준 조항 대조, F08 표현 계약 및 alias.
4. F12/F14 size/build, R02 사전 범위 검사.
5. F06/F07/R01 및 R05 성능 경로: 동일 workload baseline, 모듈별 수정.
6. R03/R04/R05 나머지 검토; Map 1.3과 후속 개정 프로파일은 명시적 선택, 실제 벤더 자료로 검증.
7. Gemini 수정 재리뷰, Claude 독립 리뷰 및 교차 검증 후 freeze. Claude 사용 한도 때문에 순차 진행하되 최종 gate 유지.

## 연동 이후 확인

기존 DSS CDR_LE 호환성 및 API/ABI, 실제 UMAA IDL >64KiB, 동일 조건 DynamicType 종단간 성능, 벤더 양방향, 실제 BE/32-bit 이식성은 별도 검증. 이전 리뷰 CDR-001~024는 ID가 다르며 자동으로 닫지 않는다.

## 처리 기록

- 2026-12-04: Gemini 보고서 접수. 14개 F (P0 3, P1 8, P2 2, P3 1), 5개 R 그룹. 원문 내용 보존(인라인 코드 Markdown 표기만 정리). 재현 코드 [F1]~[F8], evidence CSV 및 실행 로그는 리뷰에서 언급되었으나 이번 접수에 별도 파일로 제공되지 않음. GPT 검증, 코드 수정, Gemini 재리뷰 및 Claude 리뷰 모두 미수행.

- 2026-12-04 F01/F09: independently inspected f0411d2 source. F01 used full input_size instead of active frame; F09 idle check prohibited the atomic callback. Fixed monotonic public payload boundary and snapshot/restore in ReadTransaction; framing alone can update private cursor/origin/boundary in a read transaction after full validation, with no extra nesting. Public setter stays idle-only. Existing test_stability updated for new framing contract. New cdr_frame_boundary covers both versions/endians, owned/borrowed, all padding sizes, prebounded samples, failure/exception/nested rollback, successful atomic decode and XCDR1 header wrapper, scope/depth rejection and unchanged output on invalid header. Compare job compiles exact reviewed SHA and independently asserts both original symptoms. Status FIXED pending CI, including baseline reproduction. No standard profile change; R03 options policy remains open. Reviewer re-review pending. No unrelated codec changes.

- Follow-up: F02/F03 use explicit schema-aware opt-ins rather than relaxing the existing strict APIs. The adapter owns default value construction; callback-owned state is not automatically rolled back. Legacy length including external alignment padding is not enabled (1.3 §7.4.1.2 excludes it). Tracked partial/deferred entries and R01–R05 remain open; no independent review sign-off. Benchmark baseline 7189ee0, GCC x86_64 -O3, synthetic already-reserved/borrowed arrays. XCDR1 BE 8 MiB width-4 read improved 31.2%, but write was 4.0% slower on the two sampled runs; no blanket no-regression claim.

- CI 47313657670: Ubuntu GCC 15 emitted a stringop-overflow warning in the pre-existing test_buffer fixture under a new blanket -Werror. Preserve strict warnings on the library and target fuzz/evolution individually; do not suppress the warning globally. Retry CI on this revision.

## Codex review intake — 9141761 (2026-12-04)

[Original report](codex/dds-cdr-review-9141761.ko.md). IDs CDR-C01–C05 assigned here for tracking, not original reviewer identifiers. Reported Fast-CDR 2.3.2 direct bidirectional map interoperability failure is reviewer evidence, not a new execution by GPT. No source changes in intake.

| ID | Reviewer severity | Finding | Related Gemini item | Plan | Status | Fix SHA / tests |
|---|---|---|---|---|---|---|
| CDR-C01 | P1 | XCDR2 nonprimitive map count incompatibility with Fast-CDR 2.3.2 | Map Rule 15 / DDSXTY14-72 | Explicit profile, retain prior default until decision; no auto-detection; actual bidirectional test | VERIFIED | d5da722 + c6a9fd6 / vendor CI 47328447150 (32 cases across Linux/Windows); COUNTED only |
| CDR-C02 | P1 | Mutable union writer loses branch MU | New; related F11 | Additive schema-aware writer API, verify both MU values, versions and orders | VERIFIED | 44db2fa / CI 47320811911 |
| CDR-C03 | P2 | APPENDABLE read/write depth asymmetry | R04 | Define depth contract and test matched nesting | PARTIAL | cdr_depth_contract / CI 47327618672; internal DHEADER depth fixed |
| CDR-C04 | P2 | Invalid UTF-8/UTF-16 accepted | Related F10 | Define Unicode validation boundary; separate BOM/NUL policy from encoding validity | VERIFIED | 06679cc / CI 47323207952 |
| CDR-C05 | Observation (unranked) | RTPS reserved option bits rejected | R03 | Vendor evidence and explicit policy; not a confirmed interoperability defect | VERIFIED | 8bec7bf / CI 47330470980; explicit receive policy; peer capture open |

Remote 9141761 CI 47313824770: Linux/Windows 21/21 each, sanitizer 18/18, compare success; verified by CI log inspection. Prior FIXED/PARTIAL Gemini entries need per-finding evidence and reviewer re-review; do not auto-close. Codex reported local GCC 14.2 17 functional tests and Fast-CDR 2.3.2 tests; original repro code not provided. Possible unpushed Codex local changes cannot be inspected; no overwrite or force push. Final Gemini/Claude gate remains unchanged.

## Gemini re-review — 9141761 (2026-12-04)

[Full supplied report](gemini/9141761-2026-12-04-rereview.md). Reviewer resolved F01/F03/F07/F09/F11/F12/F13 (7), partial F02/F04/F06/F08/F14 (5), unresolved F05/F10 (2). R01–R05 remain open. CLOSED applies only to the original finding scope, not final release. The reviewed source CI 47313824770 passed; reviewer independently tested Linux GCC 12.2.0. Raw repro programs and CSV not supplied in this message.

| Follow-up ID | Related finding | Scope | Status |
|---|---|---|---|
| G2-01 | F01/F09 | XCDR1 read_plain_header output alias bypass | VERIFIED (CI 47327618672; independent re-review pending) |
| G2-02 | F03 | branch_present output alias bypass | VERIFIED (CI 47327618672; independent re-review pending) |
| G2-03 | F12 | size calculator finish without encapsulation | VERIFIED (CI 47327618672; independent re-review pending) |
| G2-04 | F11 | absent optional MU short/extended regression | VERIFIED (CI 47327618672; independent re-review pending) |

Next: fix F02 exact-consumption asymmetry, F04 repository regression, F08 scalar alias symmetry, G2-01/02/04 and C02 branch MU; separate commit for Float128 arrays and Map profile. F05 and F10/C04 require independent normative checks. Preserve strict default and legacy wire formats. F06/R01/R02 performance work requires matched measurement; no global no-regression claim. C01 has actual Fast-CDR evidence from Codex, not Gemini. Claude deferred; final gate unchanged.

- Follow-up implementation (this source commit, CI pending): F02 accepts HANDLED_APPENDABLE for exact XCDR2 consumption only; F04 stored both-order PID_IGNORE budget regressions; F08 scalar writer alias guard and borrowed typed-object scalar alias test (array API remains open); G2-01 and G2-02 wrapper alias guards; G2-04 absent optional MU golden bytes; C02 additive explicit branch MU overload with legacy false default and unknown-branch reader behavior tests. G2-01/02 dedicated regressions still needed. No changes to map/profile, Unicode or BE bulk policy. CdrBuffer layout unchanged. Existing CI counts do not verify these new changes.

- 44db2fa CI 47320811911: all four jobs successful. F02/F04 and C02 implementation regressions passed; re-review of these latest changes still pending. G2-04 absent optional regression passed. G2-01/02 dedicated regressions pending. F08 typed Float128 array API now implemented in this commit: canonical MSB-first scalar and array share private ordered bulk path; host-order raw API unchanged, no object layout change. cdr_float128_array covers both versions/orders, zero/single/odd/8193 elements (>128 KiB), hand-built bytes, scalar equivalence, size, truncation, overflow, alias and rollback. New CI pending, F08 remains PARTIAL until validated and re-reviewed. Typed sequence count handling remains caller/adapter responsibility; raw width=16 sequence is explicitly host-order.

- C01 map profile implementation: explicit Xcdr2MapProfile::COUNTED adds UInt32 count after DHEADER only for XCDR2 nonprimitive MAP. Existing overloads retain XTYPES_1_3_PRINTED. No format auto-detection; counted path verifies count/bound/budget and exact DHEADER consumption. cdr_map_profile uses independent golden construction matching Codex's reported Fast-CDR 2.3.2 empty and one-entry bytes (LE/BE), two-entry alignment, size parity, truncation, count mismatch, budget rollback, opposite-profile examples, and unaffected legacy encodings. No actual vendor binary executed in this commit; vendor rerun remains release-blocking. CI pending. OMG issue DDSXTY14-72 confirms missing count in 1.3 Rule 15 and subsequent correction. No default product profile chosen.

- Verified 220fd6d CI 47322123137 and d5da722 CI 47322316861: all four jobs passed for each. F08 VERIFIED pending independent re-review; C01 PARTIAL because actual Fast-CDR rerun remains required. F05 implemented after checking OMG formal/2020-02-04 printed pp.124–127 (§7.4.1.2.1, Table 34, Figure 24). Unknown short implementation-specific or reserved PIDs with MU=0 and unknown extended implementation-specific member with inner MU=0 are skipped and charged; MU=1 fails. Outer PID flags do not define extended member flags, and vendor short PIDs with marker-like low bits are not special markers. The two unspecified extended flags remain strict unsupported (future extension policy open). Extended IDs 0x3f04..0x3fff are not short reserved PID values. No discovery PID=1 change. cdr_xcdr1_extensions tests both orders, both MU values, exact budget, truncation, rollback, malformed extension length and reserved flag rejection. New CI pending, no actual vendor captures.

- F10/C04: OMG DDS-XTypes 1.3 §7.4.1.1.2 pp.121–122 requires UTF-8 and UTF-16 string representations, with no wide BOM/terminator. Added isolated detail/UnicodeValidation.h: UTF-8 rejects invalid continuation, overlong, surrogate, >U+10FFFF and embedded NUL; UTF-16 validates surrogate pairs and rejects leading FEFF/FFFE and trailing NUL as strict marker policy (these positions are ambiguous as ordinary characters). Interior NUL/FEFF preserved. Narrow UTF-8 BOM not prohibited here. Existing byte/code-unit bounds unchanged; IDL character bound and legacy non-Unicode DSS profile remain adapter responsibility. Validation occurs before writes and before read commit/publication. cdr_unicode covers valid/invalid vectors, both versions/orders, truncation, rollback, >64 KiB strings. No wire layout change for accepted values, but previously accepted malformed strings now rejected. CI and vendor/re-review pending; performance overhead not measured. Do not claim legacy DSS byte compatibility for non-Unicode payloads yet.

- CI 47323012124 (e694fe5) and 47323207952 (06679cc): all four jobs passed. F05/F10/C04 VERIFIED, pending re-review and vendor/legacy validation. R02 partial implementation: check full alignment plus payload before allocating/charging, preserve zero-count alignment semantics. Reject destination vector object/backing capacity alias with active input before swapping ownership (otherwise borrowed sample can dangle). cdr_decode_budget adds 128 KiB width 8/16 exact/truncated cases, alias and zero-count cases across both versions/orders. Existing staged vector/swap contract retained; capacity reuse and zero-init optimization deferred pending measured alternative. CI pending.

- R01: replace duplicate/handled unordered_sets with one private detail/MutableMemberTracker. Up to 32 members inline; hash overflow; required-list duplicates remain idempotent, unknown members do not satisfy required IDs. No allocation by the tracker for small structs; not a guarantee that callbacks or nested guards allocate zero. cdr_mutable_tracker covers 0/1/8/32/33/65 entries, both versions/orders, duplicates on both storage paths, missing/unknown required members, MU, budget and exception rollback. Compare job builds same new benchmark against 15bdb3337ee6ba3087244c309f591e9f33c80d5d and current, 2/8/32/33/65 members with/without required list, 1000 warmups and 10000 reads per case, three interleaved passes. No performance claim until CI output reviewed; large member counts may have a tradeoff. No layout/API/wire changes.

- R01/R02 preflight CI 47324307976 / 47324135830 all jobs successful. R01 matched Linux GCC compare, three-run median, 40/40 cases lower read time, range 27.0–54.5%; XCDR1 LE no-required 2/8/32/33/65 members 226.592/669.477/3630.04/3823.92/7377.86 -> 123.316/412.019/1651.88/1813.73/4530.18 ns. Synthetic results, not product latency; retain inline 32. R02 reuse implemented: preflight and budget before publication, reuse vector capacity via no-fail byte resize and validated common bulk copy only after successful local transaction commit. Growth still staged; native-order growth constructs directly from wire (no zero init). No callback or failing operation after reuse commit. Failure preserves destination, outer rollback still does not undo successful publication (documented). Empty sequence retains capacity. Tests both versions/orders, widths 1/2/4/8/16, lengths >64KiB, pointer identity, truncation and budget failure. CI pending; capacity reuse benchmark not yet measured.

- F06 implementation: padded native growth reserves before modifying bytes, then appends payload without zero fill. Swapped payloads >=16 KiB use a bounded 4 KiB stack chunk and pre-reserved append; smaller swapped writes retain direct resize/swap path. No uninitialized vector capacity access, no new dependency or wire/API/layout change. Full length/alias checks precede allocation. Allocation failure precedes padding or append; subsequent byte operations are nonallocating. Added boundary and partial-chunk golden vectors and transaction regression. This is a performance hypothesis until measurement: extra chunk copy may be slower on some CPUs/sizes; tune or revert if regressions observed. New matched benchmark compares b6503d7 vs current for both versions/orders, widths 2/4/8/16, 128B/128KiB/8MiB, fresh/reused output, prefixes 0/1, fresh/reused sequence output, 3 internal batches and 3 external interleaved runs. No new measured claim. CI pending.

- CI 47325223426 / 47325427394 all four jobs passed. Matched 288-case benchmark against b6503d7, medians of 3 external runs: 8 MiB reused sequence LE 52.3–57.0%, BE 47.0–56.9% shorter; reused BE writes 7.8–21.0% shorter. Fresh 128B LE writes up to 74.1% longer (43.866 -> 76.35 ns); fresh 8 MiB BE sequence reads 3.6–15.1% longer. Not all paths improved; no performance sign-off. This commit splits large chunk scratch into an out-of-line helper and restores earlier small padded growth path below 16 KiB; native reserved and aligned fast paths retained. Threshold unchanged for large chunks; hypothesis about stack-frame/compiler overhead, not a proven cause. Existing compare job reruns identical 288 cases; fresh BE sequence growth remains open. No wire/API/layout changes. CI pending.

- F14 follow-up: retrieved failed GCC 15 CI 47313657670 job 144975078468; diagnostic was std::vector fill-insert in tests/test_buffer.cpp:16, not production buffer implementation. Golden fixture now allocates its exact expected size and writes fixed indices (same expected bytes). No warning suppression. CMake applies /W4 /WX or -Wall -Wextra -Werror to all local standalone executable targets (tests and benchmarks); flags PRIVATE, no propagation to product consumers. CI pending; further warnings may surface, do not mark verified until both platforms build.

- G2-03: CdrSizeCalculator tracks successful encapsulation accounting explicitly, rejects finish on raw samples and failed header creation. Copies used by staged size calculation preserve the flag. Regression covers zero/raw 4/5/8 bytes, insufficient capacity, duplicate header, failed staged string and valid padded sample. No public signature change, internal calculator layout may change; rebuild consumers. Scope: header-presence contract only, not general finalization state machine or RTPS header validation. CI pending.

- F14 strict-build follow-up: 47326031324 and 47326134501 failed Release GCC 15 and MSVC test compilation; sanitizer and compare succeeded. GCC flagged the copied narrow-string fixture's back() (test_value.cpp:33); use bounds-checked at(7) on the known eight-byte fixture. MSVC C4456 shadowing fixed with descriptive local names in test_aggregate/test_special/test_stability. No production changes, no diagnostic suppressions, no change to test expectations. F14 and G2-03 await full Release CI.

- 03aef68 CI 47325919588 all jobs passed. Same b6503d7 baseline, 288 conditions / three-run medians: 128 KiB BE writes fresh 12.9–25.9%, reused 9.2–26.0% shorter; 8 MiB BE writes fresh 21.7–30.5%, reused 22.7–30.4% shorter. 128B fresh LE worst 52.1% slower (26.5055 -> 40.318 ns), reused BE worst 39.1% slower. Fresh BE sequence 128 KiB 6.3–38.9% slower; 8 MiB -3.9% to +0.7% improvement. Do not sign off F06/R02. This commit removes duplicate range checks for fresh swapped sequence growth and uses existing bounded large chunk append into a fresh staging vector at >=16 KiB; small growth uses direct validated swap copy. No publication before commit, no additional layout or public API changes. New threshold/partial-chunk/large fresh regression, same compare benchmark rerun. Performance tradeoff remains experimental pending CI; small array regressions remain open.

- CI 47326534291 and 47326696438: Windows Release, sanitizer and compare passed; GCC 15 Release failed on test_map_profile.cpp:68 array-bounds diagnostic in copied golden fixture. Replaced both count-byte mutations with bounds-checked at(), no changed expected bytes or diagnostic suppression. F14 remains open pending full strict build.

- c8d7f76 compare 47326696438: all 288 cases / 3-run medians captured; 8 MiB fresh BE sequence 8.2–29.1% shorter, reused 47.5–56.1%; 128 KiB fresh BE sequence 6.1–19.4% longer, 128 KiB BE write mixed/regressed and 128B reused BE write worst 95.6% longer (nanosecond-scale, noisy across runners). F06/R02 remain PARTIAL; no universal performance sign-off. C03/R04 partial: remove redundant internal DHEADER read transaction in aggregate and collection via private Xcdr2Codec helper; standalone public read_delimited retains transaction and rollback. Existing configured max_depth continues to limit active transactions and read-limit scopes independently, not schema depth. cdr_depth_contract verifies equal read/write limit for nested APPENDABLE and nonprimitive sequence (both versions/orders, 1/2/4/8/16), N+1 rejection, truncated samples, budget rollback, standalone header contract. Other nested member/optional/atomic overhead still differs; adapter must enforce schema depth separately. CI pending.

- G2-01/G2-02 dedicated regressions: real typed output objects in borrowed backing storage outside the active sample limit, no type-punned object lifetime; XCDR1 wrapper and both-version mutable union reject before publication/callback, preserve cursor/output; independent header output succeeds. Both orders. No production code change. CI pending.

- b6d4e95 CI 47327618672: all four jobs successful, including full strict Linux/Windows builds and G2-01/02/03/04 and nested APPENDABLE/collection regressions. C03/R04 remain PARTIAL for broader transaction/schema-depth contract; F06/R02 remain PARTIAL for measured regressions. C01: added opt-in actual Fast-CDR 2.3.2 interoperability executable, pinned public source commit 8df5fbde2889d5244e57f4bb3a97fa70545f5483; independent Linux/MSVC static vendor CI, raw maps XCDR1/2 LE/BE empty/single/multi and >128KiB strings, 16 cases each platform, compare bytes and decode both directions plus self roundtrips. No production vendor linkage. Test source written and committed; CI results pending. No claim of vendor exchange until test execution succeeds; no RTPS transport/RTI/Cyclone/product validation.

- c6a9fd6 CI 47328447103 all four jobs passed; actual pinned Fast-CDR 2.3.2 CI 47328447150 succeeded on both Linux and Windows (16 map cases each, self and cross decoding, exact consumption and byte equality; 131105-byte XCDR2 sample). C01 VERIFIED for COUNTED raw maps, not full DDS network interoperability or product profile decision. Independent re-review still pending. Security hardening: private repository visibility confirmed via repository API. Ordinary CI token restricted to contents: read, all checkouts nonpersistent. Vendor workflow is now manual, anonymous public fetch/build before private checkout, pin verification, no uploads. This reduces exposure but is not a sandbox or an air gap. New workflow configuration not yet executed; previous successful vendor result remains pinned to c6a9fd6. See PROJECT_SECURITY.md.

- R05 output alias follow-up: add whole-storage guards before typed result publication in XCDR1/XCDR2 headers, XCDR2 marker, Collection count, Optional presence, bool/enum/bitmask and narrow/wide owning strings (object and backing capacity). This prevents mutation of immutable borrowed data and dangling borrowed input from string swap. New cdr_output_alias uses real typed objects outside active frame but inside borrowed storage, independent positive controls, and short/long string backing allocation cases; both versions/orders. No wire or public signature changes. CI pending. Caller-owned callbacks and generic decode_atomic dynamic ownership still require nonaliasing contract; not a universal memory safety proof. R05 remains PARTIAL; LC4, reserved IDs and other collection policy still open.

- ff17562 CI 47329796482 all four jobs passed. R03/C05: OMG DDS-XTypes 1.3 §7.6.3.1.2 printed p.216 and DDSXTY13-18 define padding in lower two bits of second options octet; other bits have no interpretation in this version. Add explicit RtpsOptionsPolicy::IGNORE_UNASSIGNED for RTPS receive only, retaining strict legacy overloads and all framing/alias/rollback checks. Non-RTPS options and writer unchanged. cdr_rtps_options covers versions, valid encodings, endian, flags, padding, truncation, bounded frames and rollback. Default remains a conservative local policy, not a claim that nonzero other bits are intrinsically malformed. No vendor captures for reserved flags. CI pending.
- R05 Member ID normative disposition: 1.3 §7.2.2.4.4.4 printed p.43 contains leftover range text conflicting with §7.3.1.2.1.1 printed p.78 hash mask 0x0FFFFFFF; OMG DDSXTY14-8 explicitly corrects that leftover restriction in 1.4 beta. Do not blanket reject 0x0FFFC000..0x0FFFFFFF at generic wire layer. §7.5.2.7.5 p.193 distinguishes MEMBER_ID_INVALID sentinel from an existing dynamic member; schema adapter must not serialize unresolved descriptor sentinel as a real member. Raw codec retains 28-bit representability, adapter validation remains open. No change to default Member ID acceptance. R05 LC and collection remaining.

- R05 compact member header: OMG 1.3 §7.4.3.4.2 printed p.136 defines LC0/1/2/3 for 1/2/4/8-byte member lengths. Add explicit write_mutable_member_compact for schema-known fixed lengths; legacy writer retains LC4; XCDR1 unchanged. Shared compact_length_code helper also drives CdrSizeCalculator::compact_emheader. No new body traversal or format auto-selection; actual length is still supplied by caller, checked after one callback. LC5–7 optimization and removing pre-size for arbitrary variable bodies remain separate. Regression cdr_compact_member compares independent golden bytes and old path, both orders/versions/MU, lengths 0 through 65537 and failed length rollback. CI pending. R05 remains PARTIAL.

- 046c482 CI 47330736078 all jobs passed (compact member regression). R05 collection contract: reject invalid CollectionKind before callbacks; reject backward cursor motion in every counted read loop. Retain zero-byte counted elements for empty FINAL aggregates; delimited nonprimitive MAP retains positive-progress policy. Fixed array bound is documented as an explicit caller resource cap, not a wire count. New regression across versions/orders/kinds/primitive flags, invalid kind, zero-byte budget, rewind and rollback. No valid wire changes; CI pending.

- 43de84f CI 47333168448 all four jobs passed. R05 single-pass variable member: additive write_mutable_member_sized reserves XCDR1 extended PID or XCDR2 LC4, calls body once, patches actual uint32 length under same write transaction. No payload relocation or pre-size traversal. Existing known-length/compact APIs unchanged. XCDR1 always extended, so small members may cost 8 additional header bytes; use compact known length when available. Tests both versions/orders/MU, short and extended IDs, zero and 64KiB boundary through 131073 bytes, golden wire, readback, limit failure, callback failure/exception and outer rollback. CI pending; LC5–7 schema-dependent optimization and measured performance remain separate.

- 1f18b02 CI 47335577727 success. Added bench_sized_member (72 conditions) to compare same current code, actual calculator traversal + known-length encoding vs single-pass encoding; verify exact byte equality, force extended XCDR1 ID, fresh/reused storage, alternating three batches. Synthetic strings with up to 1024 fields, 8MiB+; no real product workload. Measurement pending. F06/R02 prior regressions remain open.

- F06/R02 performance follow-up: 7122b08 CI 47337764645 all jobs passed; 72 single-pass conditions median 8.85% shorter, max 33.22%, worst 12.97% longer. b6503d7 bulk benchmark worst small write 62.28% longer; fresh BE 128KiB sequence worst 11.24% longer. Candidate isolates conversion code via noinline and restores explicit native padding check. No semantic changes to copy/bounds/alias/transaction or large append. 100000 iterations per small batch and separate same-run immediate parent comparison added. Pending actual performance results; no universal sign-off, retain F06/R02 PARTIAL.

- F06/R02 575547f CI 47339148851 all jobs passed. Immediate parent comparison does not justify noinline on conversion: fresh BE 128KiB sequence 5/8 conditions >5% slower, no clear small-write gain. Remove hint, preserve longer batches and original padding predicate. b6503d7 comparison still shows small BE reuse regressions. Status PARTIAL, new CI pending.

- R05 LC5–7: explicit XCDR2 writer reuses first body uint32 as NEXTINT; actual body length validated against LC5 bytes, LC6 four-byte elements or LC7 eight-byte elements. Schema must select applicable LC, not infer from arbitrary payload. No format change to existing APIs. cdr_reused_length tests 48 conditions, >1MiB, rollback and size parity. CI pending. No new vendor interoperability claim.

- Pre-review: LC5–7 and removal of noinline both passed CI 47339978069 / 47339837461. Generic decode_atomic now rejects direct object overlap before decoder; indirect owned storage nonaliasing remains caller contract. New deterministic member mutation fuzz with valid seeds and callback failure/exception, atomic decode, owned/borrowed input. CI pending. No external reviews submitted.

- R02 fresh swapped candidate: use range construction + in-place byte order conversion for 16–256KiB, retain chunk path above that range and old small path. Tested strategy boundaries with independently constructed wire and truncation. Compare parent 3de55ad and b6503d7; CI pending. Prior 47339978069 still shows some fresh 8MiB and 128B write regressions; do not waive.

- Self-audit: standalone inspect_encapsulation raw output alias fixed (full supplied input range); invalid wire context and extensibility rejected before writes/callbacks. Regression cdr_rtps_options and cdr_aggregate. CI pending. No valid profile change. Callback contract still requires proper origin/patch scope and no external mutation; generic engine cannot validate schema or indirect object ownership.

- e21a638 CI 47341435590 success; medium in-place swap experiment rejected: target 128KiB fresh BE 7/8 >5% slower vs 3de55ad; all 8 slower vs b6503d7 (+14.75–41.40% time). Restore pre-experiment sequence function, retain independent tests. Increase 8MiB batch iterations from 2 to 16; compare same workload and compiler. F06/R02 PARTIAL, do not declare no-regression. std::addressof avoids overloaded operator& in generic decode_atomic. CI pending.

- F06 localized small swapped writer candidate: early direct resize/convert path below 16KiB after existing full preflight, no change to wire or large conversion. Compare a63ef23 and b6503d7. CI pending; candidate acceptance requires actual evidence.

- a63ef23 CI 47342027181 and b5340e2 CI 47342374940 completed all jobs successfully. b5340e2 small swapped branch has no target improvement vs a63ef23; reject experiment, restore exact a63ef23 writer. Archive raw evidence. Pin a63ef23 for independent pre-release review, not final freeze. F06/R02 remain PARTIAL; user performance gate unchanged. See PRE_REVIEW.md.

## Gemini a63ef23 re-review intake (REV-01..12)
REV-01/02/03 P1 accepted for correction. String dynamic payload budget, cleared reuse sequence path and sized header size parity implemented; CI pending. REV-04..12 triage pending. Reviewer reports 28 Release and 27 sanitizer tests, independent probes and 64MiB sample; not owner re-execution. Claude deferred (quota), no external transmission.

### Gemini a63ef23: independent review disposition

| ID | Severity | Owner disposition | Evidence/status |
|---|---|---|---|
| REV-01 | P1 | Accepted | 0f68c1d strings budget; CI pending |
| REV-02 | P1 | Accepted; safe capacity reuse, measure cleared vs live separately | 0f68c1d; CI pending |
| REV-03 | P1 | Accepted; additive sized header | 0f68c1d; CI pending |
| REV-04 | P2 | Accepted; preserve sample framing exception | OPEN |
| REV-05 | P2 | Verify normative range conflict and wire/API distinction; sentinel vs hash-generated IDs | OPEN |
| REV-06 | P2 | Accepted; additive explicit policy | OPEN |
| REV-07 | P2 | Measured regression accepted; scratch proposal hypothesis only | OPEN |
| REV-08 | P2 | Explicit schema-aware minimum size; preserve valid zero-size type support | OPEN |
| REV-09 | P2 | Adapter compatibility policy pending; do not weaken strict UTF default | OPEN |
| REV-10 | P3 | Consider additive union single-pass path | OPEN |
| REV-11 | P3 | Evaluate scalar performance separately; documented alias asymmetry intentional | OPEN |
| REV-12 | P3 | Add non-sequence LC5, cleared reuse and current vendor evidence | PARTIAL |

Source [Gemini a63ef23 report](gemini/a63ef23-2026-12-04-rereview.md), structured intake, not verbatim; original chat retained. Reviewer grades are not release acceptance. No probe source/log attachments received. Claude deferred.

- 0f68c1d CI 47350414048 failed cdr_map_profile on both release OSes and sanitizer; compare passed. REV-01 fix adjusted: preserve existing legacy shared element counts; independent string bytes charged up to buffer limit in legacy or configured split bytes. REV-04 and REV-06 implemented and regression tests added. CI pending.

- REV-08: additive schema-minimum collection read API; legacy zero-byte contract retained, new positive-size schemas reject impossible counts before callbacks. Regression tests added. 33b25ba CI 47351254039 Linux/sanitizer/compare passed, MSVC C4456 test local shadowing fixed. New CI pending. Adapter adoption remains required.

- REV-12 non-sequence LC5: new golden and size parity cases for strings and delimited aggregates (48), including >64KiB. Cleared reuse benchmark already added; current vendor rerun remains open. CI pending.

- e50817f CI 47353457927 all four jobs passed. REV-01/03/04/06/08 regression pass; REV-02 cleared reuse performance vs 3de55ad: 128KiB LE/BE median 31.55%/15.29% shorter, 8MiB 29.78%/20.47% shorter. Live 8MiB mixed, no universal sign-off. REV-12 LC5 string/wstring/delimited cases passed, vendor still open. REV-05 explicit write API sentinel rejection only (not whole reserved range; https://issues.omg.org/issues/DDSXTY14-8), raw decode unchanged. REV-10 additive sized union with golden/rollback tests. New CI pending.

- d8d4f1a CI 47356717964 all four jobs passed; REV-05 writer sentinel and REV-10 union regression verified. REV-07 <=512B stack scratch candidate implemented with exact padding, single insert; threshold regression tests and 320 additional write conditions, immediate-parent comparison. CI pending. No performance improvement claim.

- REV-09 partial: explicit XCDR1-only raw octet string API with strict default UTF unchanged, no auto detection or transcoding, same budget; narrow reuse path after full preflight. Tests pending CI. Actual DSS encoding and wide reuse remain open.

- REV-07 abe48db all CI success but scratch rejected due to measured regression (128B BE reuse median +3.89%, 512B +6.96% vs d8d4f1a); restore writer, retain extra cases. REV-09 b3662e6 cdr_unicode failed on both OSes/sanitizer; fixture E9 B0 A1 valid UTF-8, replace invalid continuation. Add validated wide capacity reuse, golden and rollback checks. CI pending. No release performance waiver.

- REV-11 candidate: scalar direct native copy and shared swapped converter, patch intrinsic, no alias policy change. 80 conditions against 5e8a096, golden tests. CI pending. No speed claim.

## Verified disposition after CI 47359703580
5e8a096 (47359507348) and 2fe91b2 (47359703580) both completed all four jobs successfully. REV-09 functional regressions pass, actual DSS encoding selection and string timing remain open. REV-11 accepted: all 80 scalar cases faster than 5e8a096, median by width/order: LE writes 3.83–5.50% shorter, LE reads 19.36–20.58%, BE writes 16.43–25.60%, BE reads 20.24–38.28%; worst still 2.51% shorter. Archive raw scalar CSV (480 data rows). REV-07 128B BE reused vs b6503d7 median +7.74% time, worst +10.76%, 11/16 >5%; vs d8d4f1a median 1.43% shorter, worst +0.05%. Remains open, no universal no-regression. New 64MiB payload test with explicit cap, both versions/orders, borrowed input, cleared reuse, truncation and budget rollback. String reuse bench 72 conditions, same compiler/fixture vs pre-string-change abe48db; pending. Vendor check still owner-authorized/manual only. No external data or private source transfer.

## Verified disposition after CI 47361248755
c4b7ebb completed all four jobs successfully. Synthetic 64MiB payload tests passed in Linux/Windows and sanitizer with exact overhead cap, borrowed input, cleared reuse, truncation and byte budget. REV-09 string benchmark 72 conditions against abe48db: narrow live reuse median reductions 31.65/32.80/32.27% at 128B/128KiB/8MiB; wide live reuse 14.60/5.41/5.94%; maximum regression in all conditions 4.38% (128B fresh wide). Results include scalar changes and cannot isolate reuse effect. Archive 432 raw measurements. Actual DSS encoding selection pending. REV-12 vendor LC interop and product validation remain open. REV-07 branch separation candidate retains vector lifetime safety and large chunk path; compare against c4b7ebb and b6503d7. No performance claim pending CI.

## Open-source vendor execution intake
Owner requests Fast-CDR, Fast DDS, Cyclone DDS and OpenDDS interop; RTI deferred. First-stage synthetic cross-encoding tests and private workflows added, see docs/reviews/OPEN_SOURCE_INTEROP.md. Execution pending; no vendor success claimed. REV-12 remains PARTIAL until results and wider LC/type coverage.


## First execution results (bee7c79)
- Cyclone Python CI 47364677044 job 145151121281: 40/40 both-direction value equality, 40/40 exact wire bytes. FINAL/APPENDABLE, XCDR1/XCDR2, LE/BE, 0/1/7/65537/131073 chars.
- Fast DDS 2.11.2 CI 47364677044 job 145151121779: 5/5 both-direction value equality and exact bytes; native XCDR1 DynamicPubSubType. Not a Fast DDS XCDR2 or RTPS transport claim.
- Fast-CDR 2.3.2 CI 47364676965 Linux job 145151125303: 16/16 map raw bytes, both directions and self roundtrips; Windows result not yet collected.
- OpenDDS initial job 145151121832 failed before checkout: documented DDS-3.23 tag returned manifest unknown. Replace with immutable public official package digest sha256:4c90445b5829d53e5877bf4fb40c9ba193718aadba3b614532f3849e784e72e2 (listed for latest-release on https://github.com/OpenDDS/OpenDDS/pkgs/container/opendds); identify actual version in subsequent logs. No OpenDDS serialization conclusion yet.
- Raw selected test log rows archived in evidence/bee7c79-vendor-first-pass.csv. New push reruns three vendor jobs; all scope limits remain. RTI deferred. No private source transfer to public repositories.

## Follow-up execution
2beb6eb standard CI all four jobs passed (47365016825); Fast-CDR 47364676965 Linux and Windows both passed (16 each). Cyclone Python and Fast DDS rerun passed. OpenDDS image now starts; compile failed solely on undeclared CORBA::string_free (145152331703). Use Serializer::free_string, the corresponding public allocation-family helper. Add Cyclone Python XCDR2 MUTABLE synthetic test: 10 conditions, all eight LC emitted by dds-cdr, both wire orders, empty and >64KiB payloads, required IDs, exact dds-cdr consumption, semantic cross-decode. Byte equality not required because LC4 and LC5 legal alternatives. XCDR1 MUTABLE excluded from this particular test because Cyclone Python 11.0.1 _machinery.py PLCdrMutableStructMachine deliberately pads XCDR1 parameter lengths for legacy interoperability; strict 1.3 vs vendor policy must be evaluated separately, not silently relaxed. New CI pending; no claim of pass yet. RTI deferred.

## C++ mapping verification (owner request)
494c574 vendor CI 47366126029 all three jobs passed; standard CI 47366126136 all four passed. OpenDDS 20 raw Serializer cases byte-exact, Cyclone Python 10 XCDR2 mutable cases semantic cross-decode pass, ours 4 bytes longer (different LC4/5 choice), plus 40 prior final/appendable cases; Fast DDS 5 cases byte-exact. Fast-CDR 16 each Linux/Windows from 47364676965. 107 conditions total, not all byte-exact. New separate vendor-mappings.yml implements generated type probes: OpenDDS Classic and -Lc++11 (20 each), Fast DDS 2.11.2 generated C++11 type with legacy TopicDataType API (5 XCDR1 native-order), Cyclone 11.0.1 C mapping used in C++ and ISO C++ generated serialization stream (20 each). Fast-CDR is a codec, not a DDS language binding; existing C++ API tests remain. Initial FINAL scalar/string schema, including >64KiB. Build from public dependencies before private checkout; tests offline and synthetic only. Mapping test results pending; not a claim of full OMG DDS Traditional/ISO C++ application API or network transport conformance. Fast DDS has its own C++ API and C++11 generated mapping, not a separately verified CORBA classic or OMG ISO C++ PSM. Cyclone C binding is not Traditional DDS C++ PSM. RTI remains deferred. Actual product adapters and network tests remain separate.

## Claude D-01–D-14 — 2026-12-05
See [structured intake and current-source triage](claude/a63ef23-2026-12-05-triage.md). Old a63ef23 review, not current f3ab31e. Keep original IDs reviewer-qualified. D-01/D-08 normative objections rejected, D-06 size API already present and extended legal, D-07 legacy API present with residual integration policy. D-02 explicit map profile and D-03 whole-object staging integration requirements; D-04 reusable atomic decode and D-05 schema resource budget accepted for follow-up; D-09–D-14 measured/coverage/design backlog as detailed. No new tests or production changes; no final acceptance. Gemini current-candidate independent review pending, then consolidated fixes and targeted Claude follow-up only.

## 2026-12-05: Gemini review received, focused fixes and offline validation
Gemini correctly reviewed f3ab31e (29/29 Release, 28/28 sanitizer, 10 independent probes reported, P0 none reproduced, P1 2/P2 5/P3 3). Structured intake and disposition: docs/reviews/gemini/f3ab31e-2026-12-05-intake.md. Combined with Claude older a63ef23. Core fix 023cf43 implements CDR-103, CDR-105 and CDR-101 (prefix SWAR), local actual focused Release/ASan+UBSan PASS on hash-verified subset; 13,595,246 differential UTF-8 cases pass both, 1MiB ASCII validation 12.052x median, no overall performance or full-regression claim. Evidence evidence/review-followup-023cf43.md. CDR-102 compatibility options, CDR-104/106 performance, D-05 policy, CDR-107–110 contracts/coverage pending. Prior pinned f3ab31e remains review baseline; current fixed candidate not yet reviewed. No release freeze. No Actions, paid usage or external transmission. Next continue local focused tests/fixes; keep vendor/RTI deferred, targeted Claude delta only after consolidated fixes.
