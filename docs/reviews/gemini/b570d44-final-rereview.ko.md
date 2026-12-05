# dds-cdr 최종 독립 재리뷰 보고서 (`b570d44` — R26 대응 이후)

---

## 0. 리뷰 개요, 근거 및 검증 경계

* **검토 대상:** `dds-cdr` 커밋 `b570d44bf2b3270b06e15e65c5384c793a7332e9` (이전 리뷰 기준: `26f3cfc503ee2dbbc17cf732a5136b71b524efbe`)
* **리뷰 목적:** 독립 CDR 코어 엔진의 **1단계 로컬 모듈 개발 완료 가능 여부 판정** *(제품 통합 승인 및 전 플랫폼·벤더 표준 적합성 인증이 아님)*
* **기준 표준:** OMG DDS-XTypes 1.3 (`formal/2020-02-04`) — 1.3 본문, 1.4 정오표(DDSXTY14-72), 벤더 호환 프로파일을 명시적으로 구분
* **검증 방식 구분 (중요):**
  * **리뷰어 직접 수행:** 전체 생산 소스 22개(헤더 12개 + `.cpp` 10개), `CMakeLists.txt`, 변경·신규 시험 8개(`fuzz_cdr.cpp`, `make_seeds.py`, `test_allocation_rollback.cpp`, `test_bulk_append.cpp`, `test_map_profile.cpp`, `test_rtps_options.cpp`, `test_utf16_scalar.cpp`, `test_xcdr1_extensions.cpp`)에 대한 **100% 정적 코드·수학·표준·ABI 감사**.
  * **리뷰어 미직접실행:** 현재 리뷰 환경에는 컴파일러 및 테스트 실행 샌드박스가 없어 **직접 컴파일·CTest·ASan/UBSan·libFuzzer·벤치마크 실행은 수행하지 않았습니다.**
  * **제출된 외부 실행 증거 (Part 3):** 제출자 로컬 환경(`Linux x86_64`, Debian 13, AMD EPYC 9V74, `g++ 14.2.0`, `clang++ 17.0.0`)의 원본 로그(`release.log`, `san.log`, `portable.log`, `fuzz-completion.log`, `layout-check.log`, `abi-*-missing-demangled.txt`, `consumer-exports/needed.log`, `analysis.log`, `policy-old/new.log`)를 **외부 검증 증거**로만 평가했습니다.

### 0.1 제출된 외부 실행 증거 요약 vs 미검증 항목

| 구분 | 항목 | 상태 | 비고 |
| :--- | :--- | :---: | :--- |
| **제출 증거 (Linux x86_64)** | GCC 14.2 Release (`-Wall -Wextra -Werror`) CTest 40/40 | **제출 증거 확인 (PASS, 16.45s)** | 36 functional + 4 benchmark, 실패/건너뜀/비활성 0 |
| **제출 증거 (Linux x86_64)** | Clang 17 RelWithDebInfo `ASan+UBSan` CTest 40/40 | **제출 증거 확인 (PASS, 49.45s)** | `detect_leaks=1`, `halt_on_error=1`, 0 failures |
| **제출 증거 (Linux x86_64)** | Clang 17 Release `-U__SSE2__` (Portable 분기) CTest 40/40 | **제출 증거 확인 (PASS, 16.84s)** | x86_64에서 `#else` 분기만 확인 (ARM64/BE 아님) |
| **제출 증거 (Linux x86_64)** | Clang `libFuzzer+ASan+UBSan` (`fuzz_cdr.cpp`, 19 ops) | **제출 증거 확인 (2×1M runs, exit 0)** | 시드 `20261210`/`20261211`, 초기 corpus 500, `cov: 1352/1358`, `ft: 2613/2675` *(실행 횟수 $\neq$ 무결함 증명)* |
| **제출 증거 (Linux x86_64)** | ABI 레이아웃·심볼·Consumer Hidden DSO 검증 | **제출 증거 확인 (PASS)** | 6개 타입 size/align/offset 유지, 비-`detail` 심볼 삭제 0, `dds::cdr` 외부 노출 0, 외부 `NEEDED` 0 |
| **제출 증거 (Linux x86_64)** | `ba20a73` 대비 7라운드 교차 성능 시험 (`analysis.log`) | **제출 증거 확인 (31,360 배치 / 9,133,600 호출)** | `Basic` 대용량 28/28 그룹 중앙값 개선; `policy-new.log` 1MiB fresh write 할당 `3/2/2 -> 1/1/1` |
| **미검증 (본 리뷰 & 제출자 모두 미수행)** | 리뷰어 독립 컴파일/재현, Windows MSVC(`/W4 /WX` 및 Debug `/MDd`), LLVM `libc++`, ARM64(NEON), Native Big-Endian, 32-bit, 타 벤더 DDS SDK(Fast-CDR/Cyclone/OpenDDS/RTI) 실물 상호운용, 실제 DSS/SMART DDS/UMAA 어댑터 통합 | **미검증** | 2단계 크로스플랫폼·통합 게이트로 분리 관리 필요 |

---

## 1. 기존 지적사항(`R26-01 ~ R26-08`) 대응 평가 요약

| ID | 기존 심각도 | 재리뷰 판정 | 요약 근거 |
| :---: | :---: | :---: | :--- |
| **R26-01** | P1 | **PARTIAL** | 코어 계약(`Basic` 기본 + 비신뢰 경계 `Strict` 의무 + XCDR1 `raw_string` 구분) 문서화 및 프로브 완료. 실제 어댑터의 `Strict` 적용 누락 방지는 2단계 어댑터 통합 시 검증 필요 |
| **R26-02** | P1 | **CLOSED** | SSE2 `valid_utf16_mixed` 양 Endian 마스크·`carry` 이월 수학적 정합성 확인 및 독립 오라클 `test_utf16_scalar.cpp` 추가 완료 |
| **R26-03** | P1 | **REJECTED (근거 확인)** | `width-2` 64-bit SWAR의 GCC `-O3` 지연 증가(+25.4%/+31.7%) 및 C++17 `char16_t*` 수명 규칙 위반 배제·청크 이중 복사 무이득 근거가 공학적으로 타당 |
| **R26-04** | P2 | **CLOSED** *(libc++ 실기 미검증)* | `CdrBuffer::load` capacity-fit `assign` + 성장 시 `tmp` staging/`swap` 적용 및 `owned`/`borrowed` `bad_alloc` 롤백 시험 추가 완료 |
| **R26-05** | P2 | **CLOSED** | `CdrBuffer::reserve_counted_growth`의 정렬/`origin_`/경계/오버플로/alias/롤백/ABI 정합성 정적 확인 + 320개 조건 및 할당 프로브 확인 완료 |
| **R26-06** | P2 | **PARTIAL** | Portable UTF-16 64-bit SWAR(`valid_utf16_portable`) 양 호스트·와이어 Endian 정합성 확인 완료(`CLOSED`). Portable UTF-8은 한글 저하 근거로 현행 유지(ARM64/NEON은 2단계 이관) |
| **R26-07** | P2 | **CLOSED** *(1단계 로컬 범위)* | `fuzz_cdr.cpp` 19개 op + 정확한 element/byte budget 복원 프로브 + 3종 reuse + `MutableMemberTracker`/`MemberIndex` 해시 오버플로 fault injection(총 996 실패 주입) + `test_utf16_scalar` 추가 완료 |
| **R26-08** | P3 | **CLOSED** | `PID_EXTENDED slength==8`, `WireContext::XTYPES`(4B) vs 2B `ENC_HEADER`, MAP `primitive` 양쪽 타입 계약, `OBJECT` hidden ABI 경계 명시 및 관련 시험 추가·미사용 헤더 제거 완료 |

---

## 2. `R26-01 ~ R26-08` 항목별 정밀 검토

### [R26-01] `StringValidation::Basic` 기본 정책, 신뢰 경계 위험 및 XCDR1 `raw_string` 구분
* **판정:** **PARTIAL** (독립 코어 계약 정리 완료 / 소비자 어댑터 적용은 2단계 미검증)
* **파일 · 함수 · 라인:** `CdrBuffer.h:64-67, 223`, `ValueCodec.h:26-37`, `ValueCodec.cpp:20-37, 118-136`
* **정적 검토 근거:**
  * `CdrBuffer.h:64-66` 및 `ValueCodec.h:26-37`에 ① `Basic`은 호출자 계약상 유효한 UTF-8/UTF-16을 전제하며 구조·범위·NUL·선두 BOM/말단 NUL·alias·budget·rollback 안전성을 유지하고, ② 비신뢰 네트워크 입력 어댑터는 재사용 버퍼 포함 디코딩 전에 반드시 `set_string_validation(StringValidation::Strict)`를 호출해야 하며, ③ XCDR1 `raw_string`은 비-UTF-8 레거시 옥텟 호환 전용(XCDR2 거부)임이 명확히 구분되었습니다.
  * 제출 증거 `policy-old.log` vs `policy-new.log`에서도 `Basic`이 `ba20a73`과 달리 BOM을 거부(`bom_accepted=0`)하고, `Strict`가 malformed UTF-8·고립 서러게이트·BOM을 모두 거부(`0/0/0`)함이 확인되었습니다.
* **잔여 위험 및 해결 필요성:** 코어 내부의 추가 코드 변경은 불필요하나, **어댑터 개발자가 `set_string_validation(StringValidation::Strict)` 호출을 누락할 위험**이 여전히 구조적으로 존재합니다. 2단계 어댑터 통합 시 수신 어댑터 초기화·재사용 경로에 `Strict` 강제 단위시험을 필수 게이트로 두어야 합니다.
* **성능 / ABI 영향:** `CdrBuffer`에 `StringValidation` 추가가 기존 패딩(offset 194)에 수납되어 `sizeof(CdrBuffer) == 272`, `alignof == 8` 및 기존 모든 오프셋이 보존됨(`layout-check.log`). 단, `e657c24`(기본 Strict) 대비 행동 변화는 명확히 기록됨.

---

### [R26-02] SSE2 UTF-16 `valid_utf16_mixed` 및 독립 오라클(`test_utf16_scalar.cpp`)
* **판정:** **CLOSED**
* **파일 · 함수 · 라인:** `detail/UnicodeValidation.h:129-158, 195-218`, `tests/test_utf16_scalar.cpp:1-60`
* **정적 수학 검증 (SSE2 `valid_utf16_mixed`):**
  1. **양 와이어 Endian 마스크 정합성:** `DDS_CDR_DETAIL_SSE2`는 항상 Little-Endian인 x86/x64에서만 활성화됩니다.
     * `little == true`: 각 16비트 레인이 네이티브 코드 단위이므로 `mask = 0xFC00`, `high_tag = 0xD800`, `low_tag = 0xDC00`이 `0xD800..0xDBFF`와 `0xDC00..0xDFFF`를 정확히 분류합니다.
     * `little == false` (BE wire): LE 호스트에 로드된 16비트 레인의 하위 바이트(bits 0..7)에 UTF-16 상위 바이트가 위치하므로 `mask = 0x00FC`, `high_tag = 0x00D8`, `low_tag = 0x00DC`로 바이트 스왑 없이 정확히 분류합니다.
  2. **Lane Mask & Carry 전이 검증:** `_mm_cmpeq_epi16` + `_mm_movemask_epi8`는 레인 $k \in \{0,\dots,7\}$ 일치 시 비트 $(2k, 2k+1)$을 모두 `1`로 설정합니다.
     * `expected = carry | (high << 2)`에서 `carry`는 직전 블록 레인 7의 high 서러게이트 여부(`0x0000` 또는 `0x0003`)만 가지므로 `high << 2`(비트 $2..17$)와 절대 겹치지 않습니다.
     * `(expected & 0xffffu) != low` 검사는 ① 고립 low 서러게이트(`low=1, expected=0`), ② 고립 high 서러게이트(`expected=1, low=0`), ③ 연속 high 서러게이트(`D800 D800`: 레인 1에서 `expected=1, low=0`), ④ 연속 valid 쌍(`D800 DC00 D801 DC01`) 및 ⑤ 8유닛 경계 분할 쌍(`carry = expected >> 16`)을 모두 누락·오탐 없이 판정합니다.
     * 루프 종료 후 `carry != 0`이면 `i == count` 또는 `unit(i) ∉ [0xDC00, 0xDFFF]`를 즉시 거부하고, `++i` 후 tail 스칼라 루프로 안전하게 넘어갑니다.
  3. **Prefix-to-Mixed 전환 안전성:** `valid_utf16_string` / `valid_utf16_wire`가 먼저 8유닛 단위 BMP 패스트패스(`& 0xF800 == 0xD800`)로 서러게이트가 없는 접두어를 소모한 뒤 `i`에서 `valid_utf16_mixed`로 진입하므로, 진입 시점 `carry == 0` 불변 조건이 항상 성립하며 BMP 전용 문자열의 1-compare 속도도 유지됩니다.
  4. **오라클 독립성 (`test_utf16_scalar.cpp`):** `reference()`는 SIMD 마스크가 아니라 실제 Unicode 코드포인트(`0x10000 + ((hi-0xD800)<<10) + (lo-0xDC00)`)를 복원하여 판정하는 독립 구현이며, `0x0000..0x10FFFF` 전 코드포인트 × 8레인 회전(쌍 분할 포함) + 경계값 13종 전쌍(`n=0..40`) + 길이 `1..65` × 오프셋 `0..15` × 전 위치 + 무작위 200,000건을 `LE/BE × Basic/Strict × exact-size unaligned buffer`로 검증합니다.
* **제출 증거 성능/ABI 영향:** 대용량 `Strict` UTF-16(`analysis.log` `large 3 fixture 6`)이 `ba20a73` 대비 fresh write `0.656x`, reused write `0.387x`, fresh read `1.272x`, reused read `0.500x`로 회복되었고, 서러게이트 재사용 2.95~3.61배 개선 보고(`DISPOSITION.ko.md`). 공개 ABI 영향 없음.

---

### [R26-03] `width-2` 64-bit SWAR 및 `read_wstring` Zero-Init 제거 후보의 성능·수명 근거 기각 검토
* **판정:** **REJECTED (근거 확인 — 기각 결정 타당)**
* **파일 · 함수 · 라인:** `CdrBuffer.cpp:62` (`copy_endian_array` `case 2:`), `ValueCodec.cpp:136-145` (`read_wstring`), `tests/test_bulk_append.cpp:94-150`
* **기각 타당성 독립 검증:**
  1. **`width-2` 64-bit SWAR 기각 — 타당:**
     * 제출 측정(6,048 배치, GCC 14.2 `-O3` x86_64)에서 64비트 SWAR가 BE array write/read 지연을 **+25.4% / +31.7% 악화**시켰습니다(`DISPOSITION.ko.md`).
     * **미세아키텍처 원인 분석:** `copy_swapped<uint16_t>`는 단순 16비트 로드·회전·스토어 루프이므로 GCC 14.2 `-O3`가 128비트 SSE2 벡터 명령(8× `uint16_t` 동시 스왑)으로 자동 벡터화합니다. 이를 수동 64비트 마스킹/시프트 SWAR로 바꾸면 컴파일러의 벡터화 패턴 매칭이 깨져 오히려 처리량이 하락합니다. 따라서 기존 `copy_swapped<uint16_t>` 유지가 올바른 판단입니다.
  2. **`read_wstring` 청크 `append` 및 `char16_t*` 캐스트 기각 — 타당:**
     * **C++17 객체 수명/Strict Aliasing:** 와이어 바이트(`const uint8_t*`)를 `reinterpret_cast<const char16_t*>`로 캐스팅해 `std::u16string::append`에 넘기는 것은 자연 정렬이 맞아도 C++17 `[basic.lval]` 객체 수명 규칙에 위배됩니다(`std::start_lifetime_as`는 C++23). 이를 채택하지 않은 결정은 100% 정당합니다.
     * **4KiB 스택 청크 이중 복사:** 안전한 `memcpy` 청크 경유 `append`는 `wire -> L1 stack -> heap` 이중 복사와 청크별 문자열 메타데이터 갱신을 유발하므로, 현대 x86_64 CPU(AMD EPYC ERMS/FSRM)의 고속 `memset` + 단일 `memcpy` 대비 일관된 이득을 내기 어렵습니다.
     * **검증 보강:** `test_bulk_append.cpp:94-150`에 `width-2` 꼬리/비정렬 1,056건 + `read_wstring` 4모드 × 11크기 × 2정책 × 4조합(352건, BOM 실패 후 예산 복원 포함) 회귀시험이 추가되었습니다.
* **향후 계측 가능한 가설 (1단계 범위 외, 별도 기록):**
  * C++23 전환이 허용되는 미래 환경에서는 `std::u16string::resize_and_overwrite`로 C++17 수명 위반과 이중 복사 없이 `read_wstring`의 `zero-init`을 제거할 수 있습니다(미실측 가설).
  * MSVC 또는 ARM64 등 자동 벡터화 성향이 다른 컴파일러에서는 `copy_swapped<uint16_t>`의 역어셈블 및 BE `width-2` 성능을 2단계에서 별도 실측해야 합니다.

---

### [R26-04] `CdrBuffer::load` 성장 경로 Strong Exception Guarantee 보강
* **판정:** **CLOSED** *(단, `libc++` 실기 재현은 환경 부재로 미검증)*
* **파일 · 함수 · 라인:** `CdrBufferStorage.cpp:34-53`, `CdrBuffer.h:47-48`, `tests/test_allocation_rollback.cpp:155-169`
* **정적 검토 근거:**
  * `CdrBufferStorage.cpp:43-50`:
    * `aliases_owned(v, n)`: live subrange 범위 검증 후 `memmove` + 축소 `resize(n)` (0 할당, no-throw; `borrowed_` 상태에서 `data_` 여유 용량을 가리키는 포인터는 `data_.size() == 0`이므로 `n > 0` 시 정확히 거부).
    * `n <= data_.capacity()`: `data_.assign(v, v + n)` (0 할당, `uint8_t` 복사 no-throw).
    * `n > data_.capacity()`: `std::vector<uint8_t> tmp(v, v + n); data_.swap(tmp);` — C++17 표준상 모든 STL(`libstdc++`, `libc++`, MSVC STL)에서 `tmp` 생성 중 `bad_alloc` 발생 시 기존 `data_`, `borrowed_` 상태, `pos_`, `origin_`, `payload_end_`, `budget_`이 100% 보존됩니다.
  * `test_allocation_rollback.cpp:155-169`에서 `owned`/`borrowed` 양쪽에 대해 `pos=3`, `origin=3`, `payload_end=6`, `Strict`, 잔여 예산 `1` 상태에서 `load()` `bad_alloc` 주입 후 전체 상태 보존과 재시도 성공, 이어서 capacity-fit `load()` 0-할당까지 검증합니다.
* **성능 / ABI 영향:** capacity-fit 경로 0-할당 유지, 성장 경로 1회 할당 + 포인터 swap으로 추가 복사 없음, ABI 영향 없음.

---

### [R26-05] `CdrBuffer::reserve_counted_growth` 단일 할당 최적화 정밀 감사
* **판정:** **CLOSED**
* **파일 · 함수 · 라인:** `CdrBuffer.h:199-201`, `CdrBuffer.cpp:114-128`, `ValueCodec.cpp:31, 73, 122`, `tests/test_allocation_rollback.cpp:124-153`
* **정적 안전성·정확성 감사 (7개 관점 전수 검증):**
  1. **전제 조건 및 언더플로:** 모든 호출 지점(`write_string_impl`, `write_primitive_sequence`, `write_wstring`)이 `WriteTransaction tx(b); if (!tx.valid()) return false;` 이후에 호출하므로 `b.pos_ == b.data_.size() <= b.data_.capacity()`가 보장되어 `b.data_.capacity() - b.pos_`는 언더플로하지 않습니다.
  2. **`< 7` 임계값의 정확성:** 4바이트 count 필드의 정렬 패딩은 `p ∈ {0, 1, 2, 3}`이므로 count 기록에 필요한 최대 바이트는 `p + 4 <= 7`입니다.
     * `capacity - pos_ >= 7`이면 `write_scalar(&n, 4)`가 절대 할당하지 않으므로 후속 페이로드 쓰기에서 최대 1회만 할당됩니다.
     * `capacity - pos_ < 7`이면 `reserve_counted_growth`에 진입하되, 실제 `header = pos_ + p + 4 <= data_.capacity()`이거나 `bytes == 0`이면 조기 반환(`true`)하여 불필요한 선예약이나 빈 페이로드(예: `n == 0, v == nullptr`)의 `!source` 오거부를 방지합니다.
  3. **정렬 및 `origin_` 일치성:** `padding(4, p)`가 `pos_ < origin_`을 방어하므로 `header - origin_ >= 0`이며, 후속 페이로드 정렬 `a = min(width, XCDR2 ? 4 : 8)`과 `gap = (0 - (header - origin_)) & (a - 1)`은 `write_scalar` 이후 `write_array`/`write_bytes`가 계산하는 패딩과 전 폭(`width ∈ {1, 2, 4, 8, 16}`)·전 버전(XCDR1/XCDR2)에서 정확히 일치합니다.
  4. **오버플로 및 `limit_` 방어:** `cap = min(limit_, data_.max_size())`에 대해 `pos_ <= cap`, `p <= cap - pos_`, `4 <= cap - pos_ - p`, `gap <= cap - header`, `bytes <= cap - header - gap`를 뺄셈 형태로 순차 검증하고, `growth = pos_ > cap - pos_ ? cap : pos_ * 2` 역시 오버플로 및 `limit_` 초과 없이 기하급수적(2×) 성장 특성을 유지합니다.
  5. **Aliasing 방어:** `data_.reserve(...)` 실행 전에 `aliases(source, bytes)`를 검사하므로 재할당으로 인한 dangling source 참조가 원천 차단됩니다.
  6. **중첩 `WriteTransaction` 롤백 계약:** `data_.reserve(...)`가 `bad_alloc`을 던지면 `data_` 크기·내용·커서가 미변경 상태로 유지되며, 예약 성공 후 외부 `WriteTransaction`이 롤백되면 `data_.resize(pos_)`로 논리적 버퍼 내용·크기·커서·`origin_`이 100% 원복됩니다(용량 유지는 기존 `std::vector` 기반 `WriteTransaction`의 원래 계약과 동일).
  7. **ABI 영향:** 비공개 비상수(non-virtual) 멤버 함수 1개 추가뿐이며 데이터 멤버·vtable·공개 시그니처 변화가 없어 ABI 영향은 0입니다(`layout-check.log`).
* **제출 증거 확인:** `test_allocation_rollback.cpp:124-153`의 320개 조건(XCDR1 `w=8` 중첩 `origin` 포함) PASS, `policy-new.log` 1MiB fresh write 할당 `3/2/2 -> 1/1/1`, 128B fresh write 12.7~13.7% 지연 감소(`DISPOSITION.ko.md`).

---

### [R26-06] Portable 비-x86 폴백 (`valid_utf16_portable` 및 UTF-8 폴백)
* **판정:** **PARTIAL** (UTF-16 Portable SWAR `CLOSED` / UTF-8 비-x86 고속화는 2단계 ARM64·BE 게이트 이관)
* **파일 · 함수 · 라인:** `detail/UnicodeValidation.h:71-110, 160-191, 206-210`
* **정적 수학 검증 (`valid_utf16_portable`):**
  1. **양 호스트 × 양 와이어 Endian 4조합 정확성:**
     * `swapped == false`(호스트=와이어 Endian): `memcpy`로 읽은 64비트 워드의 4개 16비트 레인이 모두 네이티브 코드 단위입니다(BE 호스트+BE 와이어에서는 레인 0이 상위 16비트에 놓일 뿐 각 16비트 레인의 비트 배치는 동일). `mask = 0xF800...`, `tag = 0xD800...` 정확.
     * `swapped == true`(LE 호스트+BE 와이어 또는 BE 호스트+LE 와이어): 각 16비트 레인의 하위 바이트(bits 0..7)에 UTF-16 상위 바이트가 위치합니다. `mask = 0x00F8...`, `tag = 0x00D8...` 정확.
  2. **Zero-Lane SWAR 수식 무결성:** `w = (w ^ tag) & mask;`에서 서러게이트 레인은 정확히 `0x0000`, 비-서러게이트 레인은 최소 `0x0008`(`swapped`) 또는 `0x0800`(`!swapped`)입니다. 최하위(LSB 기준) `0x0000` 레인 $k_{\min}$에는 하위 레인으로부터 borrow가 유입될 수 없으므로 `(w - 0x0001000100010001ULL) & ~w & 0x8000800080008000ULL`의 비트 $16k_{\min}+15$가 **항상 1**이 됩니다(거짓 음성 0). 또한 모든 비-서러게이트 레인에서는 비트 15가 `0`일 때 `lane - 1`이 비트 15를 세우지 못하며, 비트 15가 `1`이면 `~w`의 비트 15가 `0`이므로 거짓 양성도 발생하지 않습니다.
  3. **연속 서러게이트 및 경계 종료 처리:** 고립 high 서러게이트(`i == count` 또는 비-low), 고립 low 서러게이트(`else if`), 연속 valid 쌍, 쌍 직후 고립 low 서러게이트(내부 `for` 탈출 후 외부 루프에서 즉시 검출), `count == 0, p == nullptr` 모두 누락 없이 정확합니다.
* **Portable UTF-8 기각 판단:** 한글 밀집 UTF-8에서 SWAR 재진입은 매 3바이트마다 8B 워드 검사가 실패해 역효과가 나므로 기각 판단이 합리적입니다. ARM64(NEON) 및 Native BE 환경이 구축되는 2단계에서 NEON 커널 또는 Shift-free DFA를 실측 기반으로 도입하는 것이 적절합니다.

---

### [R26-07] Fuzzing 확장, 해시 오버플로 Fault Injection 및 UTF-16 오라클
* **판정:** **CLOSED** *(1단계 로컬 범위; 3절 P3 보강 메모 참고)*
* **파일 · 함수 · 라인:** `tests/fuzz/fuzz_cdr.cpp:1-76`, `tests/fuzz/make_seeds.py:1-38`, `tests/test_allocation_rollback.cpp:47-89`, `tests/test_utf16_scalar.cpp:1-60`
* **정적 검토 근거:**
  * `fuzz_cdr.cpp`가 19개 op(`0..18`)로 확장되어 `read_raw_string`, `read_float128_array`, `read_mutable_with_options(required=1, HANDLED_APPENDABLE)`, 3종 출력 재사용(`fresh`/기존값 재사용/비운 재사용 + 포인터·용량 불변성), 비정렬 입력 오프셋(`1..7`), 그리고 **선행 8B-정렬 프로브를 이용한 정확한 element(`128`) + byte(`256`/`4096`) 예산 복원 검증**까지 모두 포함했습니다.
  * `test_allocation_rollback.cpp:56-89`의 `hash_overflow()`가 `MutableMemberTracker`(33/65개) 및 `MutableUnionReader::MemberIndex`(9/41개, discriminator `0`과 선택 브랜치 `1`을 의도적으로 해시 오버플로 영역에 배치)에 대해 모든 할당 지점 `k=1..allocations`에 `bad_alloc`을 주입하고, `decode_atomic` 목적지 불변성·커서·양쪽 예산 복원·재시도 성공을 검증합니다.
  * 제출 증거상 `libFuzzer+ASan+UBSan` 2×1M runs exit 0 및 `cdr_allocation_rollback` 총 996 실패 주입 통과 확인(단, 실행 횟수 자체가 무결함을 수학적으로 증명하지는 않으며 3절의 경미한 퍼저 상관관계 메모 참고).

---

### [R26-08] 표준 세목·계약 명확화 및 경미한 정리 사항
* **판정:** **CLOSED**
* **파일 · 함수 · 라인:** `Xcdr1Codec.h:15-17`, `Encapsulation.h:5-8`, `CdrSizeCalculator.h:12-13`, `CollectionCodec.h:14-18`, `CMakeLists.txt:3-4`, `CdrBuffer.cpp:1-7`, `AggregateCodec.cpp:1-8`, `test_xcdr1_extensions.cpp:110-120`, `test_rtps_options.cpp:58-76`, `test_map_profile.cpp:89-111`
* **정적 검토 근거:**
  * XCDR1 `PID_EXTENDED` `slength == 8` (XTypes 1.3 §7.4.1.2.1 Fig. 24) 계약 명시 및 길이 `{0,4,7,8,9,12,65535}` 시험 완료.
  * `WireContext::XTYPES` 4B 프레이밍(Table 39 ID + 2B zero options)과 2B standalone `ENC_HEADER` 구분 명시 및 `CdrSizeCalculator` 일치·절단·비영 옵션 거부 시험 완료.
  * `CollectionCodec` MAP의 `primitive` 양쪽 타입(Key & Value 모두 primitive) 계약 명시 및 `map<string, int32>` vs `map<uint32, uint32>` 시험 완료.
  * `CMakeLists.txt`에 소비자 내부 `OBJECT` 타깃과 외부 DSO ABI 경계 명시, `consumer-exports.log`/`consumer-needed.log`로 심볼 은닉 및 무의존성 확인, 미사용 `<functional>`/`<utility>` 제거 완료.

---

## 3. 신규 결함 탐색 결과 (`b570d44` 기준 P0 ~ P3)

전체 생산 소스 22개와 변경·신규 시험 8개를 정적 감사한 결과, **수정 과정에서 유입된 신규 P0, P1, P2 결함은 0건**입니다. 아래 3건은 1단계 완료를 막지 않는 **P3 수준의 경미한 관찰 및 향후 보강 사항**입니다.

### [CDR-R26D-01] `valid_utf16_portable` 고립 서러게이트 시 워드 재탐색(경미한 비효율)
* **심각도 / 분류:** **P3 / 확정 (성능 미세 메모, 정확성 결함 없음)**
* **파일 · 함수 · 라인:** `source/include/dds/cdr/detail/UnicodeValidation.h:168-181` (`valid_utf16_portable`)
* **내용:** 4유닛 SWAR 워드에서 인덱스 `i+3`에만 서러게이트가 있을 때 `break` 후 `i`를 1씩 증가시키며 최대 3회 동일 서러게이트가 포함된 워드를 재탐색합니다. 정확성은 100% 보장되며(4조합 Endian 정합), 비-x86 환경에서 고립 서러게이트가 드문 일반 텍스트에 미치는 영향은 극히 작습니다.
* **수정 필요성:** 1단계 불필요. 2단계 ARM64/BE 최적화 시 필요하면 워드 내 4유닛 스캔 후 다음 정렬 블록으로 점프하도록 개선 가능.

### [CDR-R26D-02] `fuzz_cdr.cpp` 플래그 비트 상관관계 및 일부 옵션 조합 미포함
* **심각도 / 분류:** **P3 / 확정 (퍼저 탐색 다양성 보강 항목, 생산 코드 결함 아님)**
* **파일 · 함수 · 라인:** `source/tests/fuzz/fuzz_cdr.cpp:25, 33, 39, 44, 46, 54`
* **내용:**
  1. `offset = 1 + ((flags >> 5) % 7)`, `reuse = (flags >> 5) % 3`, `read_primitive_sequence`의 `width = 1 << ((flags >> 5) % 5)`가 모두 동일한 3비트(`flags >> 5`)를 공유하여 `(offset, reuse, width)` 조합이 서로 상관됩니다(예: `width == 16`은 항상 `reuse == 1, offset == 5`).
  2. `op == 8` (`read_mutable_union`)은 기본 `MutableUnionReadOptions{}`만, `op == 10` (`read_optional_xcdr1`)은 `EXACT`만 퍼징하며 `APPENDABLE` / `allow_missing_selected = true`는 미포함입니다.
* **수정 제안:** 2단계 퍼징 확장 시 입력 프리픽스를 3바이트(`op`, `flags0`, `flags1`)로 늘려 비트 상관을 풀고 `APPENDABLE` / `allow_missing_selected` / composite `decode_atomic_with_staging` 케이스를 추가 권장.

### [CDR-R26D-03] Windows MSVC Debug(`/MDd`)에서의 `test_allocation_rollback.cpp` 프록시 할당 호환성
* **심각도 / 분류:** **P3 / 가설 · 미검증 (테스트 하네스 이식성 메모, 생산 코드 결함 아님)**
* **파일 · 함수 · 라인:** `source/tests/test_allocation_rollback.cpp:18-39, 145, 168`
* **내용:** Windows MSVC Debug 런타임(`/MDd`, `_ITERATOR_DEBUG_LEVEL == 2`)에서는 `std::vector`/`std::string` 생성 시 `_Container_proxy` 힙 할당이 추가 발생합니다. 전역 `operator new`를 가로채는 `test_allocation_rollback.cpp`의 `alloc <= 1` 및 `expect_no_alloc` 단언이 MSVC Release(`/MD`)에서는 통과하더라도 Debug(`/MDd`)에서는 프록시 할당 때문에 거짓 실패할 수 있습니다.
* **수정 제안:** 2단계 Windows MSVC CI 구축 시 Release(`/MD`) 및 Debug(`/MDd`) 모두에서 확인하고, 필요 시 Debug iterator proxy 생성 시점을 `begin()` 밖으로 분리.

---

## 4. 종합 품질 감사 요약 (표준 · 안전성 · 성능 · ABI)

| 검토 영역 | 정적 판정 | 근거 요약 |
| :--- | :---: | :--- |
| **OMG DDS-XTypes 1.3 표준 적합성** | **적합** | XCDR1(8B)/XCDR2(4B) 정렬, Table 39/60 인캡슐레이션, RTPS 패딩, XCDR1 short/extended PID(`slength==8`)·sentinel·member-local `ScopedOrigin`, XCDR2 `DHEADER`/`EMHEADER` `LC 0..7`·`NEXTINT` 재사용, `CollectionCodec` Rules 7–16(1.3 printed vs COUNTED 분리, MAP 양쪽 `primitive` 계약), `Float128` MSB-first, `bitmask` Table 33 마스킹, `wstring` BOM/말단 NUL 금지(§7.4.1.1.2) 모두 표준 1.3 본문과 일치. 1.4 정오/벤더 프로파일은 전부 명시적 opt-in으로 격리됨. |
| **메모리 안전성 · Rollback · Budget** | **적합** | `ranges_overlap` 오버플로 안전, `load()` staging+swap Strong Exception Guarantee, `write_bytes` self-alias 오프셋 복구, `reserve_counted_growth` 뺄셈 경계+alias 사전 검증, `ReadTransaction`/`WriteTransaction`/`ScopedReadLimit`/`ScopedOrigin`/`LimitStack` 불변 조건, 비정렬 `memcpy`/`_mm_loadu_si128` 전수 준수. |
| **성능 특성 (제출 증거 기준)** | **목표 부합 (`Basic`) / 수용 가능 (`Strict`)** | 제출 `analysis.log`(31,360 배치) 기준 대용량 `Basic` 28/28 그룹 중앙값이 `ba20a73`보다 우수(`0.278x~0.975x`), `Strict` UTF-16도 대용량 3/4 모드에서 `ba20a73`보다 우수(`0.387x~0.656x`, fresh read `1.272x`). `Strict` 대용량 한글/혼합 UTF-8(`4.49x~9.59x`, `ba20a73`은 무검증)은 향후 고처리량 `Strict` 한글 요구가 생길 경우 SSSE3/AVX2/NEON 3-LUT로 추가 개선 여지가 있음(현재 1단계 범위 외). |
| **모듈 독립성 및 API/ABI 안정성** | **적합** | 외부 필수 의존성 0, `OBJECT` hidden 내부 결합 계약 명확(`consumer-exports/needed.log`), 6개 핵심 타입 `sizeof`/`alignof`/기존 오프셋 100% 유지(`layout-check.log`), 비-`detail` 심볼 삭제 0. |

---

## 5. 최종 판정: 1단계 독립 CDR 엔진 개발 완료 가능 여부

> ### **최종 판정: 완료 가능 (GO — 1단계 로컬 독립 CDR 엔진 개발 완료 승인 권고)**

### 5.1 판정 근거
1. **P0/P1/P2 미해결 코어 결함 0건:** `26f3cfc`에서 지적된 기술적 결함(`R26-02` SSE2 UTF-16, `R26-04` `load()` 예외 안전성, `R26-05` 단일 할당 최적화, `R26-06` Portable UTF-16 SWAR, `R26-07` 오라클·퍼저·해시 오버플로 fault injection, `R26-08` 표준 세목·ABI 문서화)이 모두 정적 결함 없이 해소되었으며, `R26-03` 기각 또한 실측 데이터와 C++17 수명 규칙에 근거한 합리적 결정으로 확인되었습니다.
2. **수정 과정 신규 유입 결함 0건:** `b570d44` 전체 생산 코드 22개 전문 재감사에서 메모리 안전성, 트랜잭션 롤백, 오버플로, 표준 와이어 포맷, ABI 레이아웃을 훼손하는 신규 결함이 발견되지 않았습니다.
3. **로컬 Linux x86_64 증거 일관성:** 제출된 원본 로그 기준 GCC 14.2 Release 40/40, Clang 17 ASan+UBSan 40/40, Clang `-U__SSE2__` 40/40, `libFuzzer` 2×1M runs, Layout/ABI/Hidden DSO 검증, 31,360배치 성능 시험이 모두 일관되게 확인됩니다*(단, 리뷰어 직접 재실행은 미수행)*.

### 5.2 완료 선언의 범위 한계 및 2단계 필수 잔여 게이트
본 판정은 **1단계 로컬 독립 CDR 코어(`dds_cdr`) 개발 완료**에 한정되며, 제품 출시 인증이나 전 플랫폼·벤더 상호운용 인증을 의미하지 않습니다. 2단계 진입 및 제품 적용 전 아래 게이트를 필수 추적해야 합니다:

1. **[보안/표준 최우선] 소비자 어댑터 신뢰 경계 적용 (`R26-01`):** DSS / SMART DDS / UMAA 수신 어댑터에서 비신뢰 네트워크 샘플 디코딩 시 `set_string_validation(StringValidation::Strict)`가 누락 없이 강제 적용되는지 통합 시험으로 검증.
2. **크로스플랫폼·STL·아키텍처 실기 검증:** Windows MSVC(`/W4 /WX`, Release 및 Debug `/MDd`), LLVM `libc++`, ARM64(NEON), Native Big-Endian, 32-bit 타깃 빌드 및 전체 CTest 통과 확인.
3. **실물 DDS 벤더 상호운용성 검증:** Fast-CDR 2.3.2, Cyclone DDS, OpenDDS(및 추후 RTI Connext DDS)와의 양방향 실물 와이어 바이트 교차 검증.
4. **제품 종단간(E2E) 통합 검증:** 실제 DSS 레거시 정합성·성능 및 UMAA `> 64KiB` 대용량 토픽 통합 성능·안정성 검증.