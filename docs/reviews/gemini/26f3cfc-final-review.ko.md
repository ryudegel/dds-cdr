# dds-cdr 최종 개발 후보(`26f3cfc`) 독립 종합 코드 리뷰 보고서

---

## 0. 문서 개요 및 검증 범위 구분

* **검토 대상:** `dds-cdr` main `26f3cfc503ee2dbbc17cf732a5136b71b524efbe` (생산 코드 `d3c7a25f8e92605dbfe1505561ef101f092c1de1`)
* **기준 표준:** OMG DDS-XTypes 1.3 (`formal/2020-02-04`) — 1.3 본문, 정오표/1.4 개정(DDSXTY14-72), 벤더 관행을 명시적으로 구분
* **리뷰 수행 방식:** **100% 정적 코드 리뷰 (리뷰어 직접 컴파일·실행 미수행)**
  * 현재 리뷰 환경에는 C++ 컴파일러 및 테스트 실행 샌드박스가 존재하지 않아 **직접 빌드·회귀시험·ASan/UBSan·libFuzzer·결함 재현 실행을 수행하지 않았습니다.**
  * Part 3(`dds-cdr-26f3cfc-part3-execution-logs.txt`)에 포함된 Linux 실행 원본 로그는 **제출된 외부 검증 증거**로만 평가하며, 리뷰어가 직접 재현한 결과로 간주하지 않습니다.

### 0.1 소스 검토 범위 및 무결성 대조 현황

| 구분 | 대상 파일 | 검토 상태 | 비고 |
| :--- | :--- | :---: | :--- |
| **Part 1 핵심 소스·빌드** | `CMakeLists.txt`, `detail/UnicodeValidation.h`, `ValueCodec.h`, `ValueCodec.cpp`, `CdrBuffer.h`, `CdrBuffer.cpp` (6개) | **전문 정적 검토 완료** | Part 1 원문 기준 (Git blob SHA 목록 대조 완료) |
| **Part 2 헤더·시험** | `AggregateCodec.h`, `CdrSizeCalculator.h`, `CollectionCodec.h`, `Encapsulation.h`, `Xcdr1Codec.h`, `Xcdr2Codec.h`, `detail/DecodeBudget.h`, `detail/MutableMemberTracker.h`, `detail/Xcdr1Compat.h`, `test_allocation_rollback.cpp`, `test_unicode.cpp`, `test_utf8_scalar.cpp`, `fuzz/fuzz_cdr.cpp` (13개) | **전문 정적 검토 완료** | Part 2 원문 기준 |
| **이전 전달 동일 SHA 구현** | `AggregateCodec.cpp`, `MutableUnionReader.cpp`, `Encapsulation.cpp`, `Xcdr2Codec.cpp`, `CdrSizeCalculator.cpp`, `CdrBufferStorage.cpp`, `Xcdr1Codec.cpp`, `CollectionCodec.cpp` (8개) | **전문 정적 검토 완료** | Part 1 `TRANSFER_NOTE` 기준 `e657c24`와 `26f3cfc`의 Git blob SHA1 동일 확인 |
| **미포함 시험·벤치마크** | 나머지 `tests/test_*.cpp`, `tests/bench_*.cpp` (34개) | **미열람 (Part 3 결과 로그만 참조)** | 요청 패키지에 원문 미포함 |

### 0.2 제출된 기존 실행 증거(Part 3) 요약 vs 미검증 항목

* **제출된 기존 실행 증거 (리뷰어 미직접실행 · 제출자 로컬 환경):**
  * OS/CPU: `Linux x86_64` (`environment.log`)
  * `Release`: `g++ 14.2.0` (`-DCMAKE_BUILD_TYPE=Release`), Ninja, CTest **39/39 PASS** (실패/건너뜀/비활성 0, `release-exit.txt = 0`, 16.89s; `cdr_utf8_scalar` 4,930,632 cases PASS, `cdr_allocation_rollback` 84 injected `bad_alloc` + 84 zero-alloc checks PASS, `cdr_fuzz` 99,503 mutation cases PASS, `cdr_composite_budget` 64MiB PASS)
  * `ASan + UBSan`: `clang++ 17.0.0` (`RelWithDebInfo`, `-fsanitize=address,undefined -fno-omit-frame-pointer`, `ASAN_OPTIONS=halt_on_error=1:detect_leaks=1`, `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`), CTest **39/39 PASS** (39.83s, `san-exit.txt = 0`)
  * `Portable 분기`: `clang++ 17.0.0` (`-U__SSE2__`, Linux x86_64), CTest **39/39 PASS** (16.02s) — x86_64에서 `#else` 분기만 확인한 것이며 ARM64/BE 실기 시험이 아님
  * *주의:* `EVIDENCE_SCOPE.ko.txt` 명시에 따라 위 로그는 생산 코드 22개 Git blob이 일치하는 직전 스냅샷에서 수행되었으며, 이후 `tests/fuzz/fuzz_cdr.cpp`만 추가 변경됨.
* **미검증 항목 (본 리뷰 및 Part 3 모두 미실행):**
  1. 리뷰어 측 독립 컴파일, CTest 39/39, ASan/UBSan 및 신규 결함 재현 실행 (**미검증**)
  2. `tests/fuzz/fuzz_cdr.cpp` 최신본의 Clang `libFuzzer + ASan + UBSan` 연속 퍼징 실행 (**미검증**)
  3. **Windows / MSVC** (`/W4 /WX`, Release 및 Debug `/MDd`에서의 `test_allocation_rollback` 포함) 빌드 및 시험 (**미검증**)
  4. **LLVM `libc++`** 환경에서의 빌드 및 `bad_alloc` 롤백 시험 (**미검증**)
  5. **ARM64 (AArch64 / NEON)** 및 **Native Big-Endian (s390x 등)** 실기·에뮬레이터 빌드 및 시험 (**미검증**)
  6. **32-bit 타깃** (`sizeof(size_t) == 4`) 빌드 및 정수 경계 시험 (**미검증**)
  7. **타 벤더 DDS SDK** (Fast-CDR 2.3.2, Cyclone DDS, OpenDDS, RTI Connext DDS) 실물 패킷 양방향 상호운용 시험 (**미검증**)
  8. 64KiB~10MiB 문자열(`Basic`/`Strict`) 및 Primitive Sequence의 실제 최신 성능 수치 교차 측정 (**미검증**)

---

## 1. 핵심 요약 및 심각도별 결함 목록

### 1.1 심각도별 집계

| 심각도 | 건수 | ID 목록 | 요약 |
| :---: | :---: | :--- | :--- |
| **P0** | **0건** | — | 표준 와이어 위반, 메모리 손상(OOB/UAF/UB), 정수 오버플로, 트랜잭션 롤백 파손 **미발견** |
| **P1** | **3건** | `CDR-R26-01`, `CDR-R26-02`, `CDR-R26-03` | `Basic` 기본 정책 신뢰 경계 위험 및 `raw_string` 계약 충돌 / UTF-16 SSE2 선두 서러게이트 시 전구간 스칼라 폴백 결함 / `read_wstring` 전체 zero-init + `width==2` 스칼라 스왑 |
| **P2** | **4건** | `CDR-R26-04`, `CDR-R26-05`, `CDR-R26-06`, `CDR-R26-07` | `CdrBuffer::load`의 `std::vector::assign` 예외 안전성(`libc++` 위험) / 미예약 문자열 쓰기 2중 할당 / 비-x86(ARM64 등) UTF-8 단발 SWAR 폴백 / UTF-16 오라클·Fuzz·Rollback 시험 공백 |
| **P3** | **1건** | `CDR-R26-08` | 표준 세목 주석·문서 명확화 (`PID_EXTENDED` >8B, `WireContext::XTYPES` 4B 프레이밍, `CollectionCodec` MAP `primitive` 계약, 미사용 헤더 정리, DSO vs OBJECT ABI 경계) |

### 1.2 1단계 로컬 독립 CDR 모듈 완료 가능 여부 판정 (요약)
* **판정: 조건부 완료 가능 (Conditional Go for Stage 1 Local Core Freeze)**
  * **근거:** P0 표준·메모리·롤백 결함이 0건이며, XCDR1/XCDR2 와이어 프레이밍·트랜잭션·예산·aliasing·SSE2 UTF-8 검증의 핵심 설계 완성도가 매우 높습니다.
  * **1단계 동결 전 해소 권고:** `CDR-R26-01`(신뢰 경계 정책 명시 또는 기본값 재확정), `CDR-R26-02`(UTF-16 SSE2 prefix-only 수정 및 UTF-16 오라클 시험 추가), `CDR-R26-03`(`read_wstring` zero-init 제거 및 `width==2` 64비트 SWAR 스왑), `CDR-R26-04`(`CdrBuffer::load` Strong Exception Guarantee 보강)는 수정 범위가 작고 API/ABI 파괴가 없으므로 1단계 완료 태그 전에 반영하는 것을 강하게 권고합니다. (상세 판정은 4절 참조.)

---

## 2. 발견사항 상세 (P0 -> P3 우선순위 정렬)

---

### [CDR-R26-01] `CdrBuffer` 기본 정책 `StringValidation::Basic` 전환에 따른 신뢰 경계 위험 및 `raw_string` XCDR2 계약 충돌
* **심각도 / 분류:** **P1 / 설계위험**
* **파일 · 함수 · 라인:**
  * `source/include/dds/cdr/CdrBuffer.h` — `enum class StringValidation` (L12), `set_string_validation` / `string_validation` (L65–67), `string_validation_` 기본값 (L219)
  * `source/src/ValueCodec.cpp` — `write_string` (L20–22), `read_string` (L35–37), `write_wstring` (L118–122), `read_wstring` (L123–146)
  * `source/include/dds/cdr/ValueCodec.h` — `write_string`/`write_raw_string` 계약 주석 (L26–36)
* **표준 / 계약 근거:**
  * OMG DDS-XTypes 1.3 Clause 7.2.2.2.1.2.1 (Unicode 9.0 UTF-8 / UTF-16 정의), Clause 7.4.1.1.2 (`String<Char8>`은 UTF-8, `String<Char16>`은 UTF-16이며 BOM·종료 NUL 금지)
  * `ValueCodec.h:33-36`: `write_raw_string` / `read_raw_string`을 `"Not an OMG XTypes UTF-8 codec. XCDR2 rejects this opt-in."`으로 명시
  * `GEMINI_REQUEST.ko.md` §1: `Basic` 정책의 표준 적합성과 신뢰 경계 적용 위험을 구분해 판단할 것
* **문제 분석:**
  1. **신뢰 경계(Trust Boundary) 위험:** `CdrBuffer` 생성 시 기본값이 `StringValidation::Basic`이므로, 외부 네트워크에서 수신한 비신뢰 RTPS 페이로드를 역직렬화하는 어댑터가 `set_string_validation(StringValidation::Strict)`를 명시 호출하지 않으면 잘못된 UTF-8(`0xFF`, overlong `C0 80`, UTF-8 surrogate `ED A0 80`)과 고립 UTF-16 서러게이트(`0xD800`)가 오류 없이 통과합니다.
  2. **행동 호환성 및 `raw_string` 계약 불일치:** `ValueCodec.h:35`는 XCDR2에서 비-UTF-8 8비트 문자열(`raw_string`)을 금지하지만, 기본 `CdrBuffer(CdrVersion::XCDR2, ...)`에서는 `ValueCodec::write_string` / `read_string`이 비-UTF-8 바이트열을 그대로 통과시킵니다(`test_unicode.cpp:102`에서도 `REV-09` XCDR2 거부 검증을 위해 `Strict`를 별도 활성화해야만 했음).
  3. **표준 적합성 구분:** 와이어 프레이밍(4B 길이, 종료 NUL, 내부 NUL 금지, wide 짝수 바이트, 선두 BOM/말단 NUL 금지, bound/budget/alias/rollback)은 `Basic`에서도 정상 유지됩니다. 따라서 `Basic` 자체는 Fast-CDR·Cyclone DDS의 기본 경로와 동일한 "신뢰 입력 전제 고속 프로파일"로서 존재 가치가 있으나, **비신뢰 역직렬화의 기본값**으로 두는 것은 실패 시 안전(Fail-Safe Default) 원칙에 반합니다.
* **최소 재현 코드 및 기대 vs 실제 결과:**
  ```cpp
  using namespace dds::cdr;
  CdrBuffer b(CdrVersion::XCDR2, Endianness::LITTLE); // 기본값: StringValidation::Basic
  const std::string bad_utf8 = "\xE9\xB0\x41";        // 잘못된 UTF-8 연속 바이트
  // 기대(신뢰 경계 / XCDR2 UTF-8 엄격 기준): false
  // 실제(현재 Basic 기본값): write_string == true, read_string == true (무음 통과)
  bool ok_write = ValueCodec::write_string(b, bad_utf8, 16);
  // 반면 raw_string은 XCDR2에서 명시 거부:
  bool ok_raw   = ValueCodec::write_raw_string(b, bad_utf8, 16); // false
  ```
* **수정 제안 (택1 또는 병행):**
  * **방안 A (Fail-Safe 권장):** `CDR-R26-02` 및 `CDR-R26-03` 수정 후 `Strict` 성능이 SSE2에서 충분히 확보되므로, `CdrBuffer` 기본값을 `StringValidation::Strict`로 두고, 이미 검증된 내부 경로·고성능 신뢰 경로에서만 `set_string_validation(StringValidation::Basic)`을 명시 opt-in 하도록 전환.
  * **방안 B (`Basic` 기본 유지 시 필수 보완):** 기본 `Basic` 정책을 유지해야 한다면, ① `CdrBuffer.h`와 `ValueCodec.h`에 **"비신뢰 네트워크 입력 수신 어댑터는 반드시 `set_string_validation(StringValidation::Strict)`를 호출해야 함"**을 규범 계약으로 명시하고, ② `CdrBuffer::make_untrusted_reader(...)` 같은 명시적 팩토리 또는 생성자 오버로드를 제공하며, ③ `Basic`(유효 Unicode 가정, 검증 생략)과 `raw_string`(XCDR1 레거시 비-UTF-8 옥텟 명시 허용)의 의미 차이를 문서화.
* **회귀 · 성능 · ABI 영향:**
  * 방안 A: `test_unicode.cpp`의 기본값 확인 1줄(`b.string_validation() == Basic`) 조정 필요; ABI 변화 없음; `Basic` opt-in 시 성능 동일.
  * 방안 B: 코드/ABI/성능 변화 없음; 단 어댑터 측 누락 시 비신뢰 입력 검증 공백 위험 잔존.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행; `test_unicode.cpp:74-96`에서 동일 동작이 코드로 확인됨) / **신뢰도: 높음**

---

### [CDR-R26-02] `valid_utf16_string` / `valid_utf16_wire` SSE2 단발(Prefix-only) 탈출 결함 — 선두 서러게이트 시 전체 구간 스칼라 폴백
* **심각도 / 분류:** **P1 / 확정** (SIMD 최적화 논리 결함 및 대용량 `Strict` UTF-16 성능 저하)
* **파일 · 함수 · 라인:**
  * `source/include/dds/cdr/detail/UnicodeValidation.h` — `valid_utf16_string` (L130–153), `valid_utf16_wire` (L155–178)
* **표준 / 계약 근거:**
  * OMG DDS-XTypes 1.3 Clause 7.2.2.2.1.2.1, Clause 7.4.1.1.2 (UTF-16 보충 평면 서러게이트 쌍 허용, 고립 서러게이트 금지)
  * `GEMINI_REQUEST.ko.md` §2.3, §2.4 (UTF-16 LE/BE wire SIMD 정확성 및 64KiB~10MiB 대용량 성능)
* **문제 분석:**
  * `valid_utf16_string` (L138–141)과 `valid_utf16_wire` (L166–169)의 SSE2 루프는 아래와 같이 **첫 번째 서러게이트를 만나는 즉시 `break`하고 다시는 SSE2로 복귀하지 않습니다:**
    ```cpp
    while (count - i >= 8) {
        const auto x = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 2 * i));
        if (_mm_movemask_epi8(_mm_cmpeq_epi16(_mm_and_si128(x, mask), tag))) break;
        i += 8;
    }
    for (; i < count; ++i) { ... } // 나머지 전체가 스칼라(바이트 조립) 루프!
    ```
  * 결과적으로 문자열 앞부분(예: 인덱스 `0..1`, `matched.cpp:33`의 `s[0]=0xd800; s[1]=0xdc00;` 패턴 또는 이모지로 시작하는 문자열)에 서러게이트 쌍이 **단 1개만 존재해도** 뒤따르는 64KiB~10MiB 전체가 SSE2를 **0회** 실행하고 스칼라 루프로 처리됩니다. 특히 `valid_utf16_wire`는 나머지 전체를 1바이트씩 shift/OR 조립(`unit(i)`)하므로 `Strict` UTF-16 대용량 역직렬화에서 SSE2 최적화가 완전히 무력화됩니다.
  * `valid_utf8_string`은 ASCII prefix 탈출 후 SSE2 mixed-block 루프(L29–70)로 진입하지만, UTF-16에는 mixed-block SSE2 루프가 빠져 있습니다.
* **최소 재현 코드 및 기대 vs 실제 결과:**
  ```cpp
  // 10MiB UTF-16 문자열: 선두에 유효 서러게이트 쌍 1개 + 나머지 5,242,878개 BMP 문자
  std::u16string s(5242880, u'B');
  s[0] = 0xD800; s[1] = 0xDC00;
  // 기대: 8유닛 단위 SSE2 브랜치리스 서러게이트 검증으로 전 구간 SIMD 가속
  // 실제: i == 0에서 첫 _mm_loadu_si128 직후 break -> 5,242,880개 전체 스칼라 루프 실행
  bool ok = dds::cdr::detail::valid_utf16_string(s, /*strict=*/true);
  ```
* **수정 제안 (순수 Baseline SSE2 브랜치리스 서러게이트 쌍 검증 — `SSSE3` 불필요, LE/BE 와이어 모두 지원):**
  ```cpp
  // UnicodeValidation.h — valid_utf16_sse2_body (8 x uint16_t per iteration, branchless)
  #if defined(DDS_CDR_DETAIL_SSE2)
  inline bool valid_utf16_sse2_bytes(const uint8_t* p, std::size_t count, bool swap_bytes) noexcept {
      const __m128i mask_fc00 = _mm_set1_epi16(static_cast<short>(0xFC00));
      const __m128i val_d800  = _mm_set1_epi16(static_cast<short>(0xD800));
      const __m128i val_dc00  = _mm_set1_epi16(static_cast<short>(0xDC00));
      __m128i prev_high = _mm_setzero_si128();
      __m128i err = _mm_setzero_si128();
      std::size_t i = 0;
      for (; i + 8 <= count; i += 8) {
          __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 2 * i));
          if (swap_bytes) {
              v = _mm_or_si128(_mm_slli_epi16(v, 8), _mm_srli_epi16(v, 8));
          }
          const __m128i masked  = _mm_and_si128(v, mask_fc00);
          const __m128i is_high = _mm_cmpeq_epi16(masked, val_d800);
          const __m128i is_low  = _mm_cmpeq_epi16(masked, val_dc00);
          // shifted_high[k] == is_high[k-1] (lane 0 gets prev_high[7])
          const __m128i shifted_high = _mm_or_si128(
              _mm_slli_si128(is_high, 2), _mm_srli_si128(prev_high, 14));
          // Valid iff every low surrogate is immediately preceded by a high surrogate,
          // and every high surrogate is immediately followed by a low surrogate.
          err = _mm_or_si128(err, _mm_xor_si128(shifted_high, is_low));
          prev_high = is_high;
      }
      if (_mm_movemask_epi8(err) != 0) return false;
      bool expect_low = (_mm_movemask_epi8(prev_high) & 0xC000) != 0;
      for (; i < count; ++i) {
          uint16_t u = 0;
          std::memcpy(&u, p + 2 * i, 2);
          if (swap_bytes) u = static_cast<uint16_t>((u << 8) | (u >> 8));
          if (expect_low) {
              if (u < 0xDC00u || u > 0xDFFFu) return false;
              expect_low = false;
          } else {
              if (u >= 0xD800u && u <= 0xDBFFu) expect_low = true;
              else if (u >= 0xDC00u && u <= 0xDFFFu) return false;
          }
      }
      return !expect_low;
  }
  #endif
  ```
  * *수학적 검증:* `shifted_high ^ is_low == 0`는 ① `is_high[k-1] == 1`이면 반드시 `is_low[k] == 1`, ② `is_low[k] == 1`이면 반드시 `is_high[k-1] == 1`을 동시에 강제합니다. 블록 경계(`k = 7` -> 다음 블록 `k = 0`)는 `prev_high`로 이월되고, 마지막 블록의 `prev_high[7]`은 `expect_low`로 tail 루프에 전달됩니다. 서러게이트가 1개든 100%든 분기 없이 전 구간 SSE2로 처리됩니다.
* **회귀 · 성능 · ABI 영향:**
  * API/ABI 영향: 없음 (`detail` 헤더 내부 변경).
  * 성능 영향 *(이론 추정, 미실측)*: 선두 서러게이트 포함 및 서러게이트 밀집 UTF-16 `Strict` 검증에서 스칼라 대비 큰 폭(수 배 수준 추정) 단축.
  * 회귀 위험: 8유닛 경계 서러게이트 쌍 및 tail 검증을 `test_utf16_scalar` 오라클로 전수 검증 필수.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행) / **신뢰도: 높음 (코드 확정)**

---

### [CDR-R26-03] `ValueCodec::read_wstring` 전체 Zero-Init(최대 10MiB+ `memset`) 및 `CdrBuffer::copy_endian_array` `width == 2` 스칼라 스왑
* **심각도 / 분류:** **P1 / 확정** (대용량 성능 결함 — `Basic`/`Strict` 양쪽 모두 영향)
* **파일 · 함수 · 라인:**
  * `source/src/ValueCodec.cpp` — `ValueCodec::read_wstring` (L136–145)
  * `source/src/CdrBuffer.cpp` — `copy_endian_array` `case 2:` (L62)
* **표준 / 계약 근거:**
  * `GEMINI_REQUEST.ko.md` §2.4 (불필요한 `memcpy`, zero-init, endian 변환, 64KiB~10MiB 대용량 데이터)
  * 내부 일관성: `ValueCodec::read_primitive_sequence` (`ValueCodec.cpp:94-116`) 및 `CdrBuffer::publish_validated_sequence` (`CdrBuffer.cpp:167-186`)에서는 zero-init을 이미 제거했으나 `read_wstring`에는 미반영
* **문제 분석:**
  1. **Fresh / Growth 경로 (`ValueCodec.cpp:142-144`):**
     ```cpp
     std::u16string tmp(count, u'\0');
     b.copy_validated_array(tmp.data(), count, 2, pad, b.swap_needed());
     ```
     10MiB wide 문자열 역직렬화 시 `tmp(count, u'\0')`로 10MiB 전체를 `0x0000`으로 채운 뒤 즉시 `copy_validated_array`로 전체를 덮어씁니다(불필요한 10MiB DRAM 쓰기 패스 추가).
  2. **Reuse 경로 (`ValueCodec.cpp:136-140`):**
     ```cpp
     if (count <= s.capacity()) {
         s.resize(count);
         b.copy_validated_array(s.data(), count, 2, pad, b.swap_needed());
         return tx.commit(true);
     }
     ```
     호출자가 재사용 전 `s.clear()`를 호출하거나(`test_allocation_rollback.cpp:58` 패턴), 이전보다 긴 문자열을 읽을 때(`s.size() < count <= s.capacity()`), `s.resize(count)`가 `[s.size(), count)` 구간 전체를 `0x0000`으로 채운 직후 덮어씁니다.
  3. **BE 16-bit 스칼라 바이트 스왑 (`CdrBuffer.cpp:62`):**
     `copy_endian_array`에서 `case 4:`는 64비트 쌍 스왑(L63–72)이 구현되어 있으나, `case 2:`는 1원소씩 `memcpy + bswap16 + memcpy`하는 스칼라 루프 `copy_swapped<uint16_t>`로 남아 있습니다. BE UTF-16 및 `sequence<uint16_t>`/`int16_t` 대용량 처리에서 64비트 SWAR 4원소 동시 스왑 대비 루프·메모리 명령 오버헤드가 큽니다.
* **최소 재현 코드:**
  ```cpp
  // 10MiB BE wstring fresh read & cleared-reuse read
  CdrBuffer b(CdrVersion::XCDR2, Endianness::BIG);
  std::u16string in(5242880, u'A');
  ValueCodec::write_wstring(b, in, in.size());
  b.seek(0);
  std::u16string out;
  ValueCodec::read_wstring(b, out, in.size()); // 10MiB zero-fill + 5.24M scalar bswap16
  b.seek(0);
  out.clear();                                 // capacity 유지, size == 0
  ValueCodec::read_wstring(b, out, in.size()); // s.resize(5242880) 다시 10MiB zero-fill!
  ```
* **수정 제안:**
  1. `source/src/CdrBuffer.cpp` (`copy_endian_array` `case 2:` 교체 — 호스트 LE/BE 무관):
     ```cpp
     case 2: {
         const size_t quads = n / 4;
         for (size_t i = 0; i < quads; ++i) {
             uint64_t x = 0;
             std::memcpy(&x, src + 8 * i, 8);
             x = ((x & 0x00FF00FF00FF00FFULL) << 8) |
                 ((x & 0xFF00FF00FF00FF00ULL) >> 8);
             std::memcpy(dst + 8 * i, &x, 8);
         }
         if (n % 4) copy_swapped<uint16_t>(dst + 8 * quads, src + 8 * quads, n % 4);
         break;
     }
     ```
  2. `source/src/ValueCodec.cpp` (`read_wstring` L136–145 교체 — zero-init 제거, 0-할당 재사용·Strong Guarantee 유지):
     ```cpp
     auto append_wire_u16 = [](std::u16string& dst, const uint8_t* src, size_t cnt, bool swap) {
         if (!swap && (reinterpret_cast<uintptr_t>(src) % alignof(char16_t) == 0)) {
             dst.append(reinterpret_cast<const char16_t*>(src), cnt);
             return;
         }
         constexpr size_t kChunk = 2048; // 4 KiB L1 stack buffer
         char16_t buf[kChunk];
         for (size_t done = 0; done < cnt;) {
             const size_t m = std::min(kChunk, cnt - done);
             const uint8_t* p = src + done * 2;
             if (!swap) {
                 std::memcpy(buf, p, m * 2);
             } else {
                 size_t i = 0;
                 for (; i + 4 <= m; i += 4) {
                     uint64_t x = 0;
                     std::memcpy(&x, p + i * 2, 8);
                     x = ((x & 0x00FF00FF00FF00FFULL) << 8) |
                         ((x & 0xFF00FF00FF00FF00ULL) >> 8);
                     std::memcpy(buf + i, &x, 8);
                 }
                 for (; i < m; ++i) {
                     buf[i] = static_cast<char16_t>(
                         (static_cast<uint16_t>(p[i * 2]) << 8) | p[i * 2 + 1]);
                 }
             }
             dst.append(buf, m);
             done += m;
         }
     };

     const bool swap = b.swap_needed();
     if (count <= s.capacity()) {
         if (count <= s.size()) {
             s.resize(count); // 축소 resize는 zero-init 없음
             b.copy_validated_array(s.data(), count, 2, pad, swap);
         } else {
             s.clear(); // capacity 유지, [s.size(), count) zero-init 제거
             append_wire_u16(s, first, count, swap);
             if (!b.seek(b.position() + pad + n)) return false;
         }
         return tx.commit(true);
     }
     std::u16string tmp;
     tmp.reserve(count);
     append_wire_u16(tmp, first, count, swap);
     if (!b.seek(b.position() + pad + n) || !tx.commit(true)) return false;
     s.swap(tmp);
     return true;
     ```
* **회귀 · 성능 · ABI 영향:**
  * API/ABI 영향: 없음 (`.cpp` 내부 변경).
  * 예외 안전성: `count <= s.capacity()` 경로는 할당 0회(no-throw), 성장 경로는 `tmp.reserve(count)` 실패 시 `s` 미변경 및 `ReadTransaction` 롤백(`test_allocation_rollback` 계약 100% 보존).
  * 성능 영향 *(이론 추정, 미실측)*: `Basic`/`Strict` 모두에서 fresh/cleared-reuse `read_wstring` 쓰기 트래픽 ~50% 감소 및 BE 16-bit 대역폭 개선 예상.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행) / **신뢰도: 높음 (코드 확정)**

---

### [CDR-R26-04] `CdrBuffer::load`의 `std::vector::assign` 호출이 C++17 Strong Exception Guarantee를 보장하지 않음 (`libc++` 상태 파손 위험)
* **심각도 / 분류:** **P2 / 확정(STL 구현 의존 예외 안전성 결함)**
* **파일 · 함수 · 라인:**
  * `source/src/CdrBufferStorage.cpp` — `CdrBuffer::load` (L34–49, 특히 L45 `data_.assign(v, v + n);`)
* **표준 / 계약 근거:**
  * ISO/IEC 14882:2017 (C++17) `[sequence.reqmts]`, `[vector.modifiers]` — `std::vector::assign(first, last)`는 Basic Exception Guarantee만 제공 (Strong Exception Guarantee 미보장)
  * `CdrBuffer` 불변 조건: `pos_ <= data_.size()` 및 실패/예외 시 기존 샘플 상태 보존
* **문제 분석:**
  * `CdrBufferStorage.cpp:45`는 비-중첩 입력 로드 시 `data_.assign(v, v + n);`을 호출한 뒤 L48에서 `reset_sample_state();`를 호출합니다.
  * `libstdc++`와 MSVC STL은 `n > capacity()`일 때 신규 할당 성공 후 기존 버퍼를 해제하지만, **LLVM `libc++`**의 `std::vector::assign`은 `n > capacity()`일 때 `clear(); __vdeallocate(); __vallocate(n);` 순서로 동작합니다.
  * 따라서 `pos_ > 0`인 기존 `CdrBuffer`에 `b.load(ext, huge_n)` 호출 시 `bad_alloc`이 발생하면, `libc++`에서는 `data_`가 이미 비워져 `data_.size() == 0`이 된 채 예외가 전파되고 `reset_sample_state()`는 실행되지 않습니다. 결과적으로 **`pos_ > data_.size()`가 되어 이후 `CdrBuffer`의 불변 조건이 파손**됩니다. (Part 3의 Linux Clang 17 시험은 기본 `libstdc++` 사용 + `test_allocation_rollback.cpp`가 `load()`에 `bad_alloc`을 주입하지 않아 미검출됨.)
* **최소 재현 코드 (`-stdlib=libc++` + `bad_alloc` 주입 시):**
  ```cpp
  CdrBuffer b(CdrVersion::XCDR2, Endianness::LITTLE);
  const uint8_t init[4] = {1, 2, 3, 4};
  b.load(init, 4);
  b.seek(4); // pos_ == 4, data_.size() == 4
  std::vector<uint8_t> big(1024 * 1024, 0xAB);
  // 1회차 operator new 실패 주입 후 b.load(big.data(), big.size()) 호출 시:
  // 기대: bad_alloc 전파, b.bytes() == {1,2,3,4}, b.position() == 4 유지
  // 실제(libc++): data_.size() == 0, b.position() == 4 (불변 조건 파손!)
  ```
* **수정 제안 (`source/src/CdrBufferStorage.cpp:43-47` 교체):**
  ```cpp
  } else if (n <= data_.capacity()) {
      // Capacity suffices: no allocation, uint8_t copy cannot throw.
      data_.assign(v, v + n);
  } else {
      // Stage allocation first for portable Strong Exception Guarantee across all STLs.
      std::vector<uint8_t> tmp(v, v + n);
      data_.swap(tmp);
  }
  ```
* **회귀 · 성능 · ABI 영향:**
  * API/ABI 영향: 없음.
  * 성능 영향: 재사용(`n <= capacity`) 경로 0 할당 동일, 성장(`n > capacity`) 경로 1회 할당 + 포인터 swap으로 `assign`과 동일.
  * 회귀 시험: `test_allocation_rollback.cpp`에 `CdrBuffer::load()` 성장 실패 시 기존 `bytes()`/`position()` 보존 케이스 추가.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행) / **신뢰도: 높음**

---

### [CDR-R26-05] 미예약(Fresh) `CdrBuffer`에서 `write_string` / `write_wstring` / `write_primitive_sequence` 2중 힙 할당 및 `write_bytes` self-alias zero-init
* **심각도 / 분류:** **P2 / 확정** (불필요한 할당·복사)
* **파일 · 함수 · 라인:**
  * `source/src/ValueCodec.cpp` — `write_string_impl` (L31–32), `write_primitive_sequence` (L73–74), `write_wstring` (L120–121)
  * `source/src/CdrBuffer.cpp` — `write_bytes` (L216–218)
* **표준 / 계약 근거:** `GEMINI_REQUEST.ko.md` §2.4 (불필요한 allocation, zero-init, memcpy)
* **문제 분석:**
  1. 미예약 `CdrBuffer`에서 `write_string` / `write_wstring` / `write_primitive_sequence`를 호출하면:
     * 1단계: `b.write_scalar(&n, 4)`가 `data_.resize(pos_ + p + 4, 0)`으로 **4B 1차 힙 할당**을 수행하고,
     * 2단계: 직후 `b.write_bytes(..., n)` 또는 `b.write_array(...)`가 `4 + len`바이트 **2차 재할당 + 4B 재복사**를 수행합니다.
     * `test_allocation_rollback.cpp:49`의 `allocations` 루프가 이 2중 할당 경로를 그대로 실행하고 있습니다.
  2. `CdrBuffer::write_bytes` (L217)의 self-alias 분기는 `data_.resize(pos_ + n)` 후 `std::memcpy`를 수행해 self-append 시 `n`바이트 zero-init이 먼저 발생합니다(빈도가 낮은 경로이므로 경미).
* **수정 제안:**
  * `ValueCodec`은 이미 `friend class ValueCodec`(`CdrBuffer.h:198`)이므로, `CdrBuffer`에 비공개 헬퍼 `bool reserve_append_additional(size_t total_bytes)`(미예약 시 `std::max(end, growth)` 1회 예약, `limit_` 및 `max_size()` 초과 검증 포함)를 두고 `write_string_impl`, `write_wstring`, `write_primitive_sequence`가 `write_scalar` 호출 직전에 `p + 4 + payload_bytes`를 1회 선예약하도록 개선.
  * `reserve` 실패(`bad_alloc`) 시 `WriteTransaction`은 아무것도 수정되지 않은 상태에서 안전 롤백됩니다.
* **회귀 · 성능 · ABI 영향:**
  * API/ABI 영향: 없음 (비공개 멤버 함수만 추가, 데이터 멤버 변화 없음).
  * 성능 영향 *(추정, 미실측)*: Fresh `CdrBuffer` 문자열·시퀀스 쓰기에서 힙 할당 2회 -> 1회 축소 (소형~대용량 fresh write 지연시간 단축).
  * 회귀 주의: `test_allocation_rollback.cpp`의 `allocations` 횟수가 2 -> 1로 줄어들어도 `check(allocations > 0)` 계약은 그대로 통과함.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행) / **신뢰도: 높음**

---

### [CDR-R26-06] 비-x86(ARM64 NEON 등) 플랫폼에서 `valid_utf8_string` 단발 SWAR 폴백 잔존 및 이식성 개선점
* **심각도 / 분류:** **P2 / 확정** (아키텍처 이식성 및 비-x86 성능 저하)
* **파일 · 함수 · 라인:**
  * `source/include/dds/cdr/detail/UnicodeValidation.h` — `valid_utf8_string` `#else` 분기 (L71–87) 및 SSE2 `unsigned` 마스크 (L40–50)
* **표준 / 계약 근거:** `GEMINI_REQUEST.ko.md` §2.3, §2.5 (portable fallback, ARM64/native BE에서의 가정 및 정적 위험)
* **문제 분석:**
  1. `DDS_CDR_DETAIL_SSE2`가 정의되지 않는 모든 비-x86 타깃(ARM64 Linux/Windows, RISC-V, Big-Endian 서버)에서는 `valid_utf8_string`이 L76–86의 **단발성(prefix-only) 8B SWAR** 후 L88–110의 **5단 스칼라 분기 사다리**로 떨어집니다. 따라서 ARM64에서 `Strict` 모드 혼합 UTF-8을 처리하면 x86_64 개선 이전의 심각한 분기 예측 실패 저하가 그대로 재현됩니다.
  2. 마찬가지로 `valid_utf16_string` / `valid_utf16_wire`도 `#else` 분기에서 SWAR 없이 1코드단위 스칼라 루프만 실행합니다.
  3. SSE2 경로(L40–50)의 `unsigned carry`, `expected = carry | (lead << 1) | (lead3 << 2) | (lead4 << 3)`는 `expected`가 비트 18까지 사용하므로, `unsigned` 대신 명시적 `uint32_t`를 사용하는 것이 의도와 폭 보장이 명확합니다(SSE2 타깃에서는 `unsigned`가 32비트이므로 현재 UB는 아님).
* **수정 제안:**
  * Portable `#else` 경로의 UTF-8 스칼라 루프를 **9-상태 Shift-free DFA (`constexpr` 테이블) + 재진입 64비트 SWAR ASCII 패스트패스**로 교체하고, UTF-16 `#else` 경로에도 64비트 SWAR 비-서러게이트 패스트패스를 추가(LE/BE 호스트 완전 독립).
  * 2단계 ARM64 검증 환경 확보 시 `#if defined(__ARM_NEON) || defined(__aarch64__) || defined(_M_ARM64)` NEON 커널 추가.
* **회귀 · 성능 · ABI 영향:** API/ABI 변화 없음; 비-x86 `Strict` 혼합 UTF-8/UTF-16 성능 대폭 개선 *(추정, 미실측)*.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행; Part 3의 Clang `-U__SSE2__`는 39/39 기능 통과만 확인, 성능 미측정) / **신뢰도: 높음**

---

### [CDR-R26-07] 시험 커버리지 공백 (UTF-16 SIMD 오라클 부재, `fuzz_cdr.cpp` 바이트예산·재사용 미검증, `test_allocation_rollback` 맵 오버플로 미포함)
* **심각도 / 분류:** **P2 / 확정** (시험 검증 공백)
* **파일 · 함수 · 라인:**
  * `source/tests/test_unicode.cpp` (전체)
  * `source/tests/fuzz/fuzz_cdr.cpp` (L25–44)
  * `source/tests/test_allocation_rollback.cpp` (L41–92)
* **문제 분석:**
  1. **UTF-16 Differential Oracle 및 SIMD 경계 ASan 시험 부재:** `test_utf8_scalar.cpp`는 4,930,632건의 전수/경계/비정렬 exact-size ASan 시험으로 `valid_utf8_string`을 강력하게 검증하지만, `valid_utf16_string`/`valid_utf16_wire`에는 대응하는 오라클 시험이 없습니다. `test_unicode.cpp`는 16개 소형 케이스와 끝에만 서러게이트가 있는 1개 장문만 시험합니다. 특히 `CDR-R26-02` 수정 시 8유닛 SSE2 경계(`pos = 7, 8`, `15, 16`), 비정렬 오프셋(`0..15`), exact-size 힙 할당, 서러게이트 밀집 문자열을 전수 검증하는 `test_utf16_scalar`가 반드시 필요합니다.
  2. **`fuzz_cdr.cpp` 검증 누락:**
     * 실패 시 L43에서 `b.consume_elements(128)`만 확인하고 **바이트 예산(`4096`) 복원**은 검증하지 않습니다.
     * `read_string` / `read_wstring`이 소형 `"old"`(비재사용)만 시험하며, **사전 예약된 재사용 버퍼(`capacity >= 128`, 비어 있음 vs 기존 값 있음)**, **비정렬 시작 오프셋**, `read_raw_string`, `read_float128_array`, `read_mutable(required / HANDLED_APPENDABLE)`가 퍼징 대상에서 빠져 있습니다.
  3. **`test_allocation_rollback.cpp` 누락 경로:** `CdrBuffer::load()` 성장 실패(`CDR-R26-04`), `MutableMemberTracker` 32개 초과 `unordered_map` 오버플로 실패, `MutableUnionReader::MemberIndex` 8개 초과 `unordered_map` 오버플로 실패 시 롤백 시험이 빠져 있습니다. 또한 Windows MSVC Debug(`/MDd`)의 `_Container_proxy` 할당 특성하에서 `expect_no_alloc` 및 `allocations` 단언 호환성이 아직 미검증입니다.
* **수정 제안:**
  * `tests/test_utf16_scalar.cpp` 신규 추가 (독립 스칼라 오라클 대비 LE/BE × `Basic`/`Strict` × 경계/비정렬/exact-size/서러게이트 밀집 전수 시험).
  * `fuzz_cdr.cpp`에 실패 시 바이트 예산 복원 검증(`consume_string_bytes`/시퀀스 4096B 소비 확인) 및 재사용 출력 버퍼·`read_raw_string`·`read_float128_array` 케이스 추가.
  * `test_allocation_rollback.cpp`에 `load()`, `MutableMemberTracker`(>32), `MutableUnionReader`(>8) `bad_alloc` 주입 케이스 추가.
* **회귀 · 성능 · ABI 영향:** 생산 코드 영향 없음; 회귀 방어력 강화.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행) / **신뢰도: 높음**

---

### [CDR-R26-08] 표준 세목 주석·계약 명확화 및 경미한 정리 사항 (통합)
* **심각도 / 분류:** **P3 / 확정**
* **항목별 내역:**
  1. **`source/src/Xcdr1Codec.cpp:74` (`PID_EXTENDED` 길이 엄격 검사):** `length != 8`을 거부합니다. OMG DDS-XTypes 1.3 §7.4.1.2.1 Figure 24의 현재 정의(8B)에 부합하나, 향후 확장 헤더 크기 증가(`length > 8`) 시 스킵하지 않고 거부하는 정책임을 `Xcdr1Codec.h` 주석에 명시 권장.
  2. **`source/src/Encapsulation.cpp:41-52` (`WireContext::XTYPES` 4B 프레이밍):** `WireContext::XTYPES`에서도 2B `ENC_HEADER`(XTypes 1.3 Table 39) + 2B `0x0000` 옵션 = 4B를 기록·요구합니다. RTPS(Table 60, 4B)와 정렬 일관성이 좋으나, 순수 2B `ENC_HEADER`와 혼동하지 않도록 `Encapsulation.h`에 "4B 헤더(2B ID + 2B zero options)"임을 명시 권장.
  3. **`source/include/dds/cdr/CollectionCodec.h:11-23` (`MAP` `primitive` 인자 계약):** OMG DDS-XTypes 1.3 §7.4.3.5.3 Rules (13)–(16)상 Map의 `primitive == true`는 **Key와 Value 둘 다 primitive일 때만** 해당합니다(`map<string, int32>`는 `primitive == false`). 헤더 주석에 이 계약을 명시 권장.
  4. **`source/src/CdrBuffer.cpp:5`, `source/src/AggregateCodec.cpp:5` 미사용 헤더:** `<functional>`(`CdrBuffer.cpp`), `<utility>`(`AggregateCodec.cpp`)는 사용처가 없으므로 제거 권장.
  5. **`source/CMakeLists.txt:6` (`OBJECT` + `hidden` 가시성 vs DSO ABI):** 현재 `dds_cdr`는 제품 내부에 정적 결합되는 `OBJECT` 라이브러리(hidden visibility, STL 타입 공개 API 사용)로 설계되어 있습니다. 향후 별도 공유 라이브러리(`.so`/`.dll`)나 진단용 DSO로 배포할 경우 `DDS_CDR_API` export 매크로 및 STL 비노출 ABI 경계가 필요함을 빌드/설계 문서에 구분 명시 권장.
* **실행 여부 / 신뢰도:** 정적 확인(미직접실행) / **신뢰도: 높음**

---

## 3. 집중 검토 항목별 정적 감사 결과 (1~10번 체크리스트)

| 검토 영역 | 정적 판정 | 핵심 확인 근거 |
| :--- | :---: | :--- |
| **1. OMG DDS-XTypes 1.3 표준 적합성** | **적합 (주의 1건)** | XCDR1 8B / XCDR2 4B 최대 정렬(`CdrBuffer.cpp:17`), Table 39/60 Encapsulation ID(`Encapsulation.cpp:5-8`), RTPS padding(`Encapsulation.cpp:68-78`), XCDR1 short/extended PID·sentinel·member-local `ScopedOrigin`(`Xcdr1Codec.cpp`, `AggregateCodec.cpp`), XCDR2 `DHEADER`/`EMHEADER` `LC 0..7` 및 `NEXTINT` 재사용(`Xcdr2Codec.cpp:36-62`, `AggregateCodec.cpp:173-189`), `CollectionCodec` Rules 7–16 및 XCDR2 Map 프로파일 분리(`XTYPES_1_3_PRINTED` vs `COUNTED`), `Float128` canonical MSB-first(`ValueCodec.cpp:154-160`), `bitmask` 미사용 비트 마스킹(`ValueCodec.cpp:187`, Table 33). 단 `Basic` 기본값의 UTF-8/UTF-16 생략 계약 명확화 필요(`CDR-R26-01`). |
| **2. XCDR1/XCDR2 직렬화·역직렬화 정확성** | **적합** | `CdrSizeCalculator` 전 메서드(`ScopedOrigin`, `sized_member_header`, `compact_emheader`, `finish_rtps_encapsulation`, `string`, `wstring`, `sequence`, `enum_value`, `bitmask_value`)가 실제 emitted wire와 바이트 단위 일치 확인. `MutableUnionReader` 1회 스캔 + `MU=1` 중복 차단 + `allow_missing_selected` opt-in 정합. |
| **3. C++17 메모리 안전성 · 수명 · Aliasing** | **양호 (P2 1건)** | `ranges_overlap`(`CdrBuffer.cpp:249-255`) 오버플로 안전; `read_string`/`read_wstring`/`read_primitive_sequence` 객체+용량 이중 alias 차단; `write_bytes` self-alias 재할당 후 `offset` 복구(`CdrBuffer.cpp:212-219`) 안전; `borrow_input` 소유 버퍼 중첩 차단; 비정렬 접근 전 구간 `std::memcpy`/`_mm_loadu_si128` 사용(UB 없음). 단 `CdrBuffer::load`의 `std::vector::assign` `libc++` 예외 보장 보강 필요(`CDR-R26-04`). |
| **4. 중첩 Transaction 및 예외 Rollback** | **적합** | `ReadTransaction`(`pos_`, `origin_`, `payload_end_`, `limit_floor_`, `limits_`, `budget_`), `WriteTransaction`(`data_.resize(pos_)`, `pos_`, `origin_`, `patch_floor_`), `ScopedOrigin`, `ScopedReadLimit`, `LimitStack` strong exception safety, `decode_atomic`/`decode_atomic_with_staging` 모두 정적 불변 조건 일관. Part 3 제출 증거에서도 84건 `bad_alloc` 주입 통과(단 `load`/맵 오버플로 추가 필요, `CDR-R26-07`). |
| **5. UTF-8 / UTF-16 SIMD 최적화 정확성** | **UTF-8 적합 / UTF-16 결함(P1)** | **SSE2 UTF-8 (`UnicodeValidation.h:16-70`):** signed `_mm_cmpgt_epi8` 부등식(`c0=-64, c2=-62, e0=-32, ed=-19, f0=-16, f4=-12, a0=-96, n90=-112`), `expected = carry \| (lead<<1) \| (lead3<<2) \| (lead4<<3)`, `size - i >= 17` overlapping load `y`, `carry in {0,1,3,7}` tail 검증 모두 **수학적으로 정확함** 확인. **SSE2 UTF-16 (`UnicodeValidation.h:133-171`):** 정확성은 유지되나 첫 서러게이트에서 즉시 `break`하여 재진입하지 않는 최적화 결함 확인(`CDR-R26-02`), 및 UTF-16 오라클 시험 누락(`CDR-R26-07`). |
| **6. Basic / Strict 검증 정책 적절성** | **정책 보완 필요(P1)** | `Basic`의 구조적 안전성(길이/범위/bound/NUL/BOM/말단 NUL/alias/budget/rollback)은 견고하며 `Strict` 검증도 약화되지 않음. 그러나 `Basic`이 기본값인 상태에서 비신뢰 네트워크 역직렬화 누락 위험 및 XCDR2 `raw_string` 정책과의 개념 충돌 해소가 필요(`CDR-R26-01`). |
| **7. 불필요한 할당 · 복사 · 성능 저하** | **개선 필요(P1/P2)** | `read_wstring` fresh/cleared-reuse 전체 zero-init + `copy_endian_array` `width==2` 스칼라 스왑(`CDR-R26-03`), fresh `write_string`/`write_wstring`/`write_primitive_sequence` 2중 힙 할당(`CDR-R26-05`), ARM64 등 비-x86 `Strict` UTF-8 단발 SWAR 폴백(`CDR-R26-06`). |
| **8. 64KiB 이상 대용량 데이터 처리** | **구조 적합 (성능 P1)** | `append_large_array`(4KiB 스택 청크), `publish_validated_sequence`, `copy_validated_swapped_sequence`, `write_mutable_member_sized`(64KiB 초과 시 XCDR1 `PID_EXTENDED` / XCDR2 `LC4` 무재배치), 64MiB 복합 예산 분리(`DecodeBudget`) 모두 정상. 대용량 `read_wstring` zero-init 및 UTF-16 SSE2 수정 후 완성도 확보. |
| **9. 모듈 독립성 및 API/ABI 안정성** | **적합 (경계 명시 필요)** | 외부 필수 의존성 0, `DDS_CDR_BUILD_FASTCDR_INTEROP=OFF` 기본 격리, `CdrBuffer`에 `StringValidation` 추가가 기존 6B 패딩 슬롯에 수납되어 `sizeof(CdrBuffer)` 및 기존 멤버 오프셋 유지. 단 기본 동작 변화(`Basic` 기본값)와 `OBJECT` hidden 내부 코어 vs 공개 DSO ABI 구분 명시 필요(`CDR-R26-01`, `CDR-R26-08`). |
| **10. 추가 필요 시험 및 잠재적 결함** | **보강 필요(P2)** | UTF-16 오라클/경계 시험, `fuzz_cdr.cpp` 바이트 예산·재사용·미포함 API 확장, `test_allocation_rollback` `load()` 및 맵 오버플로 추가(`CDR-R26-07`), 그리고 Windows MSVC / ARM64 / BE / libFuzzer / 타 벤더 교차 검증 수행 필요. |

---

## 4. 잔여 위험 및 1단계 개발 완료 가능 여부 의견

### 4.1 잔여 위험 목록 (2단계 및 제품 통합 전 통제 필요)
1. **비신뢰 네트워크 경계의 `Basic` 오용 위험 (높음):** 어댑터가 `set_string_validation(Strict)`를 빠뜨리면 XCDR2/XCDR1에서 비정상 UTF-8/UTF-16이 애플리케이션 계층으로 유입됩니다(`CDR-R26-01`).
2. **플랫폼 미검증 위험 (중~높음):** Windows MSVC(`/W4 /WX`, 특히 Debug `/MDd`에서의 `test_allocation_rollback` `operator new` 교체 동작), ARM64(NEON), Native Big-Endian, 32-bit 타깃이 단 한 차례도 실빌드·실행되지 않았습니다.
3. **실물 DDS 벤더 상호운용 미검증 (중):** 자체 roundtrip 및 Golden vector는 표준 정합성의 필요조건이지 충분조건이 아닙니다. Fast-CDR 2.3.2, Cyclone DDS, OpenDDS, RTI Connext와의 실물 바이트 교차 검증(특히 XCDR2 Map 프로파일, XCDR1 `PID_EXTENDED`/legacy padding, `wstring` 서러게이트/BOM, `Float128` 배열)이 필요합니다.
4. **연속 Fuzzing 미수행 (중):** `tests/fuzz/fuzz_cdr.cpp`가 최신 스냅샷에서 보강되었으나 Clang `libFuzzer + ASan + UBSan` 연속 실행 기록이 아직 없습니다.

### 4.2 1단계 로컬 독립 CDR 모듈 완료 가능 여부 최종 의견

> **최종 판정: 조건부 완료 가능 (Conditional Go — 소규모 P1/P2 마감 패치 후 1단계 로컬 코어 완료 선언 권고)**

1. **아키텍처·표준·안전성 기반은 1단계 완료 수준에 도달했습니다.**
   * 전체 22개 생산 파일을 정적 검토한 결과 **P0 결함(표준 와이어 위반, 메모리 손상, UB, 롤백 파손, 정수 오버플로)은 0건**입니다.
   * SSE2 UTF-8 검증기, XCDR1/XCDR2 코덱, `CdrSizeCalculator` 일치성, `DecodeBudget`, `ReadTransaction`/`WriteTransaction`, `MutableMemberTracker`, `MutableUnionReader` 모두 상용 수준의 방어적 설계를 갖추고 있습니다.
2. **1단계 완료 태그 전에 아래 4건의 소규모 패치(API/ABI 비파괴)를 마감하는 것을 권고합니다:**
   * **[필수 1 · `CDR-R26-01`]** `Basic` vs `Strict` 기본 정책 최종 확정 및 신뢰 경계 계약 명시
   * **[필수 2 · `CDR-R26-02`]** `UnicodeValidation.h` UTF-16 SSE2 브랜치리스 서러게이트 검증 교체 + `test_utf16_scalar` 오라클 시험 추가
   * **[필수 3 · `CDR-R26-03`]** `ValueCodec::read_wstring` zero-init 제거 + `CdrBuffer::copy_endian_array` `width == 2` 64비트 SWAR 스왑
   * **[권장 4 · `CDR-R26-04`]** `CdrBuffer::load` 3줄 보강으로 `libc++` 포함 전 STL Strong Exception Guarantee 확보
3. **1단계 로컬 완료 선언의 범위 한계 명시:**
   * 위 패치 적용 후 Linux x86_64에서 GCC Release + Clang ASan/UBSan + Clang `-U__SSE2__` CTest 전체 통과 및 `libFuzzer` 1차 실행이 완료되면, **"1단계 독립 CDR 코어 로컬 개발 완료"** 선언이 타당합니다.
   * 단, 이는 **제품 출시 인증이나 크로스플랫폼/벤더 상호운용 인증이 아니며**, Windows MSVC · ARM64 · Native BE 빌드 검증 및 타 벤더 실물 패킷 상호운용 검증, DynamicType/DSS 어댑터 통합 시험은 **2단계 게이트**로 명시적으로 분리하여 추적해야 합니다.