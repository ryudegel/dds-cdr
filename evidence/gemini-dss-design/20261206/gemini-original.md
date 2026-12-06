# DynamicType / dds-cdr 통합 아키텍처 독립 사전 설계 검토 보고서

- **작성일:** 2026-12-06
- **검토 대상:** DynamicType(DSS) (`bea16edd...`) 및 신규 `dds-cdr` / `dds_serialization` 초기 후보 (`bde0c241...`)
- **검토 성격:** 사전 설계 방향성 독립 평가 (구현 완료 승인 또는 성능 검증 아님)

---

## 1. 종합 판정 및 검토 범위

### 1.1 종합 판정: **CONDITIONAL GO (조건부 진행)**

공통 상위 모듈(`dds_serialization`)에서 **Wire Plan(직렬화 실행 계획)**과 **Access Plan(소비자 데이터 접근)**을 분리하고, 중간 `DynamicData` 복제 없이 Static/Dynamic 공통 실행 경로를 구축하려는 큰 방향성은 타당합니다.  
다만, 현재 제시된 초기 후보(`FinalPlan.h`의 `TypedAccess` 콜백 + `std::variant` 방식)를 DSS에 그대로 확장 적용할 경우 **핫패스 성능 회귀**, **Legacy SHM/IPC 데이터 호환성 파손**, **XTypes 메타데이터 누락에 따른 비표준 와이어 생성** 위험이 높으므로 아래 4가지 선결 조건을 충족하는 전제하에 진행할 것을 권고합니다.

1. **Access 계층 재설계:** 멤버별 함수 포인터 + `uint32_t id` 동적 탐색 + `std::variant` 반환 구조를 제거하고, 동결된 스키마 기준의 **인덱스 기반 슬롯 바인딩(Direct Slot Access)** 또는 **Compiled Access Table**로 단순화할 것.
2. **Legacy vs 표준 XCDR 프로파일 명시적 분리:** SHM 저장, UDP IPC, `@key`/`@cond` 인덱스 경로의 기존 바이트 포맷과 외부 DDS 통신용 OMG 표준 XCDR1/2 경로를 분리하고, 기존 비표준 동작을 표준 와이어에 복제하지 말 것.
3. **XTypes 메타데이터 명시적 검증/거부:** `CTypeRegistry`에 누락된 extensibility, member ID, union discriminator 타입 등을 임의 추정하지 말고, 표준 직렬화 시 필수 메타데이터 부재 타입은 명시적으로 거부(Fail-Fast)할 것.
4. **Opt-in Spike 선행 검증:** 2차/3차 기능 확장 전, DSS 대표 타입 1~2종에 대해 얇은 Opt-in Spike로 성능·메모리·정합성을 실측할 것.

### 1.2 검토 범위 및 사실/추측 구분

본 검토는 **전체 소스 ZIP 없이 요청서에 발췌된 헤더/구현 일부와 설명만을 근거**로 수행되었습니다. 과거 초기 개발 당시의 설계 의도나 기억에 의존하지 않고, 현재 발췌본에서 확인된 사실과 미확인(추정) 영역을 엄격히 구분합니다.

- **확인된 사실 (발췌본 근거):**
  - `include/CTypeRegistry.h`: `MemberDescriptor`, `TypeDescriptor` 필드 구성, `total_array_elements()`의 `uint32_t` 곱셈, `find_union_member_by_disc`의 미매칭 시 첫 멤버 반환 로직 존재.
  - `include/CDynamicInstance.h`: `FieldValue` `std::variant` 구성, `schema` 포인터 + `unique_ptr<Impl>` PIMPL 구조, 공개 proxy의 경로 문자열/복사 반환.
  - `src/CDynamicInstance.cpp` (2375–2414, 2764–2890 부근): `to_cdr_buffer` / `from_cdr_buffer` / `calculate_cdr_size` 진입점, `member_slots_[i]` 또는 `values.find()` 접근, optional 1바이트 presence flag, union discriminator `int32_t` 고정 표현, primitive collection의 `vector<uint8_t>` 저장.
  - `serialization/include/dds/serialization/FinalPlan.h`: `Kind(U32, U64, String, Octets)`, `ReadField`/`WriteField` 포인터 variant, `TypedAccess<T>` 함수 포인터 기반 get/edit, `FinalSchema` 및 `TypedFinalPlan<T>`, 독립 stage factory + `noexcept swap`.
- **미확인/추정 영역 (전체 소스 확인 필요):**
  - `DssShmDataStore`, `DssUdpIpcAndAgent`, `@key`/`@cond` 추출 경로가 `to_cdr_buffer()`를 직접 호출하는지, 별도 직렬화기를 쓰는지 여부.
  - `CdrStream`의 헤더/정렬(4B vs 8B max alignment)/trailing padding/endian 처리 세부 구현.
  - `CTypeRegistry` 파서(XML/IDL) 및 캐시 직렬화 포맷, `schema_hash` 생성 알고리즘.
  - `CDynamicInstance::Impl`의 정확한 메모리 레이아웃, `member_slots_`와 `values` 맵의 병행 유지 이유.

---

## 2. P0 / P1 / P2 / P3 위험 분석표

| 등급 | 위험 항목 | 근거 (파일 / 함수 / 라인) | 재현 방법 | 예상 영향 | 제안 수정 | 회귀 시험 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **P0** | **Legacy SHM/IPC 와이어와 OMG 표준 XCDR 간 비호환** | `src/CDynamicInstance.cpp` (2764–2890 부근): optional 1B flag, union disc `int32_t` 고정, `CdrStream` 헤더/패딩 | Optional 멤버 또는 `int8`/`uint16`/`enum` union disc를 포함한 타입을 기존 엔진과 신규 표준 XCDR1/2 엔진으로 각각 직렬화 후 바이트 비교 | SHM에 이미 저장된 레코드, UDP 알림 프레임, `@key`/`@cond` 검색 키가 신규 엔진 교체 시 즉시 파손되거나 무음 오동작(Silent Corruption) | `LegacyDssCdr` 프로파일과 `StandardXcdr1/2` 프로파일을 명시적으로 분리. SHM/IPC 내부 포맷은 버전 헤더 도입 전까지 기존 엔진 또는 별도 호환 모드 유지 | 기존 엔진 출력 vs 신규 엔진 출력 바이트 단위 비교(Golden Vector Test) 및 SHM CRUD/UDP/@key/@cond 통합 회귀 |
| **P0** | **`TypedAccess` 콜백 + `variant` 구조의 핫패스 성능 회귀** | `FinalPlan.h`: `ReadField (*get)(const T&, uint32_t)` + `std::variant` 타입 체크 | 멤버 50개 이상인 UMAA 구조체를 10만 회 직렬화할 때, 기존 `member_slots_[i]` 직접 순회 대비 `TypedAccess` 경유 시 간접 호출 + ID 매핑 + variant 분기 비용 측정 | 멤버당 간접 함수 호출(인라이닝 불가) + `uint32_t id` → 슬롯 변환 + variant tag 검증이 누적되어 기존 엔진보다 느려질 가능성 매우 높음 | `uint32_t id` 기반 콜백 대신, **스키마 동결 시 확정된 슬롯 인덱스(`uint32_t slot_idx`)**와 **직접 멤버 접근자(또는 `Impl` friend 바인딩 테이블)** 사용 | 동일 스키마/데이터에서 기존 엔진 vs 신규 Raw vs 신규 Framework vs DSS End-to-End 벤치마크 (Section 4 참조) |
| **P0** | **배열 크기 계산 `uint32_t` 오버플로우 및 비신뢰 입력 방어 부재** | `include/CTypeRegistry.h`: `total_array_elements()` (`uint32_t` 곱셈) | 다차원 배열(예: `[65536][65536]`)이 정의된 스키마 로드 또는 악의적 시퀀스 길이(예: `0xFFFFFFFF`)가 담긴 CDR 버퍼를 `from_cdr_buffer()`에 입력 | 정수 오버플로우로 인한 0바이트/소용량 할당 후 힙 버퍼 오버런, 또는 수 GB 할당으로 인한 OOM 크래시 | `uint64_t` 승격 곱셈 + 최대 요소 수/바이트 상한 검증을 파서 및 `FinalSchema` 빌드 단계에 강제. 네트워크 역직렬화 경로는 Strict 경계(남은 버퍼 크기 < `count * min_elem_size` 즉시 거부) 적용 | Fault Injection 테스트: 오버플로우 배열 차원, 절단된 버퍼, 과대 length prefix 입력 시 예외/false 반환 및 RSS 급증 없음 확인 |
| **P1** | **Union 미매칭 Discriminator 처리의 표준 위반** | `include/CTypeRegistry.h`: `find_union_member_by_disc` (매칭/default 없을 때 첫 멤버 반환) | Default 분기가 없는 Union에 정의되지 않은 discriminator 값을 설정해 직렬화/역직렬화 수행 | OMG XTypes/CDR 표준에서는 매칭 분기가 없으면 멤버를 직렬화하지 않아야 하나, 첫 멤버를 잘못 직렬화하여 벤더 간(RTI/FastDDS/CycloneDDS) 와이어 불일치 및 데이터 오염 발생 | `find_union_member_by_disc`가 `nullptr`(또는 invalid index)을 반환하도록 수정. 표준 CDR 경로에서는 미매칭 시 body skip(또는 Strict 모드 정책에 따라 거부) | default 없는 Union에 미정의 discriminator 입력 시 타 오픈소스 DDS(CycloneDDS/FastDDS)와 상호운용성 테스트 |
| **P1** | **XTypes 필수 메타데이터 누락 및 임의 추정 위험** | `include/CTypeRegistry.h`: `TypeDescriptor`, `MemberDescriptor`에 extensibility, member ID, bitmask, map, wstring, union disc type 부재 | `@appendable`/`@mutable`, 명시적 `@id(100)`, `map<K,V>`, `bitmask`가 포함된 IDL/XML 로드 후 XCDR2 직렬화 시도 | 모든 타입을 `FINAL` 및 순차 member ID(0,1,2...)로 암묵 추정할 경우 XCDR2 DHEADER/EMHEADER 불일치로 외부 DDS와 통신 불가 | `CTypeRegistry` 내부에 XTypes 메타데이터 필드 추가(공개 ABI 영향 최소화). 메타데이터가 불완전한 타입의 표준 XCDR2 직렬화 요청 시 임의 추정 금지, 명시적 에러 반환 | 미지원/누락 메타데이터 타입에 대한 Negative Test (반드시 실패 코드 반환 검증) |
| **P1** | **Staging + `noexcept swap`의 대용량 메모리 피크(RSS) 및 Lock 점유** | `FinalPlan.h`: 역직렬화 시 독립 stage factory + 성공 시 `noexcept swap` | 10MiB~64MiB 페이로드를 반복 역직렬화(특히 `CDynamicInstance` 재사용 시나리오 및 SHM 락 내부 호출 시) | ① 재사용 대상 `CDynamicInstance`의 기존 `vector`/`string` capacity를 버리고 매번 새 stage 할당 → 할당 횟수 폭증 및 Peak RSS 2배 증가. ② `shared_ptr` 중첩 트리 전체 재생성 비용 | ① `CDynamicInstance::Impl` 재사용 가능한 scratch/stage 버퍼 풀 또는 호출자 제공 stage 지원. ② SHM 락은 **역직렬화 완료 후** `swap`/복사 시점에만 최소한으로 획득 | 1MiB/10MiB/64MiB 반복 역직렬화 시 Peak RSS, malloc count, SHM lock hold time 계측 |
| **P2** | **스키마 캐시 수명, 64비트 해시 충돌, 재귀 타입** | `README.md`, `CDynamicInstance.h`: `schema` 포인터, 64비트 스키마 해시 | 레지스트리 파괴 후 `CDynamicInstance` 접근, 또는 자기 참조(재귀) 구조체/시퀀스 스키마로 Wire Plan 생성 시도 | 레지스트리 해제 시 Dangling Pointer(UAF), 순환 참조 시 Wire Plan 생성 무한 재귀(Stack Overflow), 해시 충돌 시 잘못된 플랜 매핑 | Wire Plan 캐시 키는 `(Registry Instance ID + TypeDescriptor* 또는 Frozen Schema Generation + Representation + TrustMode)` 복합 키 사용. Plan 빌더에 방문 집합(visited set)으로 재귀 깊이/순환 감지 | 순환 참조 스키마 로드 테스트, 멀티스레드 동시 Plan 조회(TSan), 레지스트리 생명주기 테스트 |
| **P2** | **`vector<uint8_t>` 기반 Primitive Collection의 Alignment / Endian 안전성** | `src/CDynamicInstance.cpp` (2764–2890): primitive collection을 `vector<uint8_t>`로 저장 | Big-Endian(CDR_BE) 스트림에서 `sequence<double>` 또는 `array<uint32>` 역직렬화, 또는 `uint8_t*`를 `double*`로 직접 캐스팅 | Strict Aliasing 위반(UB), 비정렬 접근(일부 아키텍처 SIGBUS/성능 저하), BE 환경에서 바이트 스왑 누락 | `std::memcpy` 기반 타입 안전 읽기/쓰기 및 `ByteSpan` 뷰 사용. LE 동일 엔디안 + 연속 버퍼일 때만 `memcpy` bulk fast-path 허용, BE 시 요소별 byte-swap 수행 | UBSan/ASan 활성 상태에서 CDR_LE 및 CDR_BE 양방향 primitive sequence/array 왕복 테스트 |
| **P3** | **성능 기준선 부재 및 미검증 Bridge** | `bench.cpp`, `adapters/dds_cdr/README.md` | `bench.cpp` 실행 결과 확인 | `bench.cpp`는 XML 로딩 시간만 측정하며, `adapters/dds_cdr`는 layout 시험만 통과해 실제 직렬화 성능 회귀를 감지할 수 없음 | Section 4의 전용 직렬화 벤치마크 하네스 구축 및 기존 `adapters/dds_cdr`를 Opt-in Spike로 재편 | CI/로컬 회귀 벤치마크 자동화 |

---

## 3. 추천 아키텍처, 대안 비교 및 핵심 설계 질문(A~E, G) 검토

### 3.1 핵심 설계 질문별 분석

#### [질문 A] Wire Plan / Access Plan 분리 타당성 및 `TypedAccess` 성능 회귀 대안
- **분리 타당성:** 매우 적합합니다. XCDR1/2 프레이밍, 정렬(alignment), 경계 검사, 바이트 오더 처리(Wire Plan)는 타입 메타데이터에만 의존하므로 스키마 동결 시 1회 컴파일하여 불변(Immutable) 객체로 공유할 수 있습니다.
- **기존 메타데이터 재사용 위치:** `TypeDescriptor::resolved_members`는 typedef와 상속이 이미 해소된 평탄화 목록이므로, Wire Plan의 **Opcode/Instruction 배열**을 생성하는 입력으로 1:1 매핑하기에 이상적입니다. `CDynamicInstance::Impl::member_slots_[i]`는 `resolved_members[i]`와 동일한 인덱스를 가지므로, 문자열 맵(`values.find()`)을 완전히 배제하고 **`slot_index` 기반 $O(1)$ 직접 접근**으로 연결해야 합니다.
- **현재 `TypedAccess`의 위험:**
  - `FinalPlan.h`의 `ReadField (*get)(const T&, uint32_t member_id)`는 멤버마다 ① 간접 함수 포인터 호출, ② `member_id` → 내부 슬롯 변환(switch 또는 map lookup), ③ `std::variant` 생성 및 호출측 `std::holds_alternative`/`std::get` 분기를 수행합니다.
  - 이는 기존 `CDynamicInstance.cpp`의 직접 루프(`member_slots_[i]` + `std::visit`)보다 분기 예측 실패와 호출 오버헤드가 증가할 가능성이 높습니다.
- **권장 대안 (Flat Bound Op / Compiled Access):**
  - Static 타입과 Dynamic 타입 모두 **"멤버 ID 탐색"을 실행 시점이 아니라 Plan 생성 시점(Compile-time 또는 Schema-freeze 시점)**으로 끌어올려야 합니다.
  - **Static 타입:** `offsetof` 또는 컴파일 타임 멤버 포인터 테이블 기반의 `DirectFieldOp` (또는 템플릿 코드 생성).
  - **Dynamic 타입 (`CDynamicInstance`):** `dds_core` 내부의 `friend` 어댑터가 `CDynamicInstance::Impl::member_slots_` 배열의 베이스 포인터(`FieldValue*`)를 직접 넘겨받고, Wire Plan의 각 명령어(`Op`)가 `slot_idx`로 즉시 인덱싱(`slots[op.slot_idx]`)하여 `std::get_if<ExpectedType>`으로 접근합니다. (간접 함수 호출 및 `std::visit` 다중 디스패치 제거)

#### [질문 B] `Impl` 직접 접근, C++17 `ByteSpan` 안전성 및 스키마 캐시/동시성
- **직접 접근 및 `ByteSpan` 안전성:**
  - C++17에서는 `std::span`이 없으므로 경량 `ByteSpan { const uint8_t* data; size_t size; }` 및 `MutableByteSpan { uint8_t* data; size_t size; }`를 `dds_serialization`에 정의합니다.
  - `FieldValue`의 `std::vector<uint8_t>`(primitive array/sequence 저장소)를 읽을 때 `reinterpret_cast<const uint32_t*>(vec.data())`는 **Strict Aliasing 및 Alignment UB**를 유발합니다.
  - **안전 규칙:**
    - Host Endian == Wire Endian(예: x86_64 LE ↔ CDR_LE)이고 primitive 배열이 연속 메모리인 경우: `std::memcpy(dst, src, count * elem_size)`로 단일 bulk copy 수행 (UB 없음, 최신 컴파일러에서 SIMD 자동 벡터화).
    - Endian이 다른 경우(CDR_BE): 요소 단위로 `std::memcpy`로 로컬 스칼라에 읽은 뒤 `bswap` 수행 후 기록.
    - Borrowed input(외부 버퍼 참조)은 역직렬화 호출 수명 내에서만 유효하며, `CDynamicInstance` 내부로 수명이 누수되지 않도록 반드시 소유 복사(또는 명시적 수명 계약)해야 합니다.
- **스키마 캐시 키, 수명, 동시성:**
  - **캐시 키:** 64비트 스키마 해시 단독 키는 충돌 위험이 있으므로 금지합니다. `(const TypeDescriptor* schema_ptr, uint64_t registry_epoch, EncodingKind enc, TrustMode mode)`를 키로 사용하거나, 가장 단순하게는 **`TypeDescriptor` 내부(또는 `CTypeRegistry`의 동결 시점)에 `std::shared_ptr<const WirePlan>` 슬롯을 직접 보관**하는 것이 해시 조회 자체를 없애고 레지스트리 수명과 100% 일치시켜 가장 안전하고 빠릅니다.
  - **재귀 참조:** Plan 빌더는 `TypeDescriptor*` 방문 스택을 유지하여 자기 참조/상호 참조 시 무한 재귀를 막고, 중첩 구조체는 `SubPlanRef`(인덱스 참조)로 지연 연결(Lazy/Indirection)해야 합니다.
  - **동시 실행:** 동결된 `WirePlan`은 완전 불변(`const`)이므로 락 없이 멀티스레드 동시 직렬화/역직렬화가 가능합니다.

#### [질문 C] OMG XTypes 표현력 확장 (ABI & SHM Layout 영향 최소화)
- 현재 `CTypeRegistry.h`의 `TypeDescriptor`/`MemberDescriptor`만으로는 OMG XTypes 1.3을 완전히 표현할 수 없습니다.
  - **누락 항목:** `ExtensibilityKind` (`FINAL`, `APPENDABLE`, `MUTABLE`), 명시적 `member_id` (및 자동 해시 ID 규칙), `is_must_understand`, `union_discriminator`의 실제 타입(현재 `int32_t` 가정 위험), `enum` bit_bound(8/16/32), `bitmask`, `map<K,V>`, `wstring`/`wchar`, `int8`/`uint8` 구분.
- **ABI 및 SHM Layout 보호 전략:**
  - `include/CTypeRegistry.h`가 공개 ABI에 노출되어 있다면 기존 구조체 멤버의 순서/크기를 변경하지 말고, **`CTypeRegistry` 내부 PIMPL 또는 별도 내부 테이블(`unordered_map<const TypeDescriptor*, XTypesMeta>`)**에 확장 메타데이터를 저장하는 방식을 우선 검토합니다. (만약 `CTypeRegistry.h` 자체가 내부용이거나 Minor 버전 업이 허용된다면 구조체 말단에 추가).
  - **명시적 거부 정책:** `XTypesMeta`가 설정되지 않은(또는 파싱되지 않은) 타입으로 XCDR2 `APPENDABLE`/`MUTABLE` 직렬화를 요청하면, 임의로 `FINAL`이나 순차 ID를 추정하지 말고 `ErrorCode::MissingXTypesMetadata`를 반환해야 합니다.

#### [질문 D] Legacy 호환 위험 및 프로파일 분리/이행 전략
- **위험:** 기존 `CDynamicInstance.cpp`는 ① Optional을 1바이트 presence flag로 인코딩(XCDR1 표준은 PL_CDR/PID 또는 XCDR2 EMHEADER 사용), ② Union discriminator를 `int32_t`로 고정(표준은 discriminator 실제 타입 폭 사용), ③ `CdrStream`의 헤더/trailing padding 규칙이 OMG XCDR1/2와 다를 가능성이 큽니다.
- **전략:**
  1. **이중 프로파일(Dual Profile) 명확화:**
     - `WireProfile::DSS_LEGACY_V1`: 기존 SHM 저장, UDP IPC, `@key`/`@cond` 바이트 추출용. 기존 엔진을 그대로 유지(성능/정합성 검증 전 삭제 금지).
     - `WireProfile::OMG_XCDR1_LE/BE`, `OMG_XCDR2_LE/BE`: 외부 DDS(RTI/FastDDS/CycloneDDS) 상호운용용. 신규 `dds_serialization` 엔진으로 구현하며, 기존 Legacy 버그(예: union 미매칭 시 첫 멤버 반환)를 절대 복제하지 않음.
  2. **이행(Migration) 전략:** SHM 헤더 또는 레코드 메타데이터에 `wire_format_version` 필드가 없다면, 당분간 SHM/IPC 내부는 `DSS_LEGACY_V1`을 유지하고, 외부 DDS 브리지(DSSAGENT) 경계에서만 `OMG_XCDR1/2`를 적용하는 것이 기존 배포 시스템의 저장 데이터를 깨뜨리지 않는 가장 안전한 경로입니다.

#### [질문 E] Staging / `noexcept swap` 적합성 및 Strict 입력 경계
- **문제점:** `CDynamicInstance::Impl`은 `std::vector<FieldValue>`와 중첩 `std::shared_ptr<CDynamicInstance>` 트리를 가집니다. 매 역직렬화마다 새 `Impl` 트리를 할당(stage)하고 `swap`하면:
  - 기존 인스턴스에 이미 확보된 `std::string`, `std::vector<uint8_t>`, 중첩 `CDynamicInstance` 메모리를 전혀 재사용하지 못합니다.
  - 10MiB~64MiB 대용량 데이터에서 Peak RSS가 2배로 뛰고, `malloc`/`free` 비용이 직렬화 비용을 압도합니다.
- **권장 설계:**
  - **Trusted Local / Reuse 경로 (`Basic` 모드):** 호출자가 보유한 재사용 가능한 `StageBuffer` (또는 `CDynamicInstance` 스왑용 예비 인스턴스 1개)를 `clear()`(capacity 유지) 후 역직렬화하고 성공 시 `noexcept swap`합니다. 실패 시 원본은 손상되지 않으며(Strong Exception/Rollback Guarantee), 2회차부터는 힙 할당이 0에 수렴합니다.
  - **Untrusted Network 경로 (`Strict` 모드):** 반드시 `Strict` 경계 검사(최대 중첩 깊이, 최대 시퀀스/문자열 길이, 잔여 버퍼 크기 선검증)를 통과해야만 메모리를 할당하도록 강제합니다.
  - **SHM 트랜잭션:** 역직렬화 및 staging은 **반드시 SHM 락 외부(로컬 메모리)**에서 수행하고, 완료된 결과만 락 내부에서 짧게 반영하여 lock hold time을 최소화합니다.
  - **C/Python/C# ABI 영향:** `CDynamicInstance`가 PIMPL(`unique_ptr<Impl>`)이므로, `Impl` 포인터 자체를 `swap`하는 것은 외부 핸들 주소(C API의 `void*` 핸들)를 유지하므로 C/Python/C# ABI에 안전합니다. 단, 중첩 객체의 raw 포인터를 외부에 캐싱해 둔 호출자가 있다면 swap 후 무효화됨을 문서화해야 합니다.

#### [질문 G] Opt-in Spike 필요성 및 기존 Bridge 처리 방향
- **결론: 반드시 얇은 Opt-in Spike를 선행해야 합니다.**
- 2차/3차(APPENDABLE/MUTABLE, Union, Map, Nested 전체)를 구현한 뒤 DSS에 연결하면, `TypedAccess` 병목이나 `Impl` 수명 문제로 대규모 재작성이 발생할 위험이 큽니다.
- **기존 `adapters/dds_cdr` Bridge 판단:** 현재 layout 시험만 존재하는 초기 bridge는 **실험용 프로토타입으로 격리(폐기 예정)**하고, DSS 내부(`dss_core`)에 컴파일 타임 플래그(`DSS_ENABLE_EXPERIMENTAL_CDR_V2=OFF` 기본 비활성)로 보호된 Opt-in Spike를 두어 대표 UMAA 타입 2종(단순 flat struct + primitive sequence/string 포함 중첩 struct)으로 End-to-End 정합성 및 성능을 먼저 검증하는 것을 권장합니다.

---

### 3.2 아키텍처 대안 비교

| 비교 항목 | 대안 1: 현재 초기안 (`TypedAccess` 함수 포인터 + `variant`) | 대안 2: **권장안 (Compiled Wire Plan + Slot-Direct Adapter)** | 대안 3: 완전 템플릿 기반 (Header-only Static/Dynamic 통합) |
| :--- | :--- | :--- | :--- |
| **실행 방식** | 멤버마다 `get(obj, id)` → `variant` → tag 검사 → 직렬화 | 동결 시 `WireOp[]` 생성. DSS는 `Impl::member_slots_[op.slot]` 직접 접근, Static은 `FieldOffset/Traits` 직접 접근 | Static은 템플릿 인라인, Dynamic은 별도 인터프리터 |
| **핫패스 성능** | 낮음 (간접 호출 + ID 탐색 + variant 오버헤드) | **높음** (인덱스 직접 접근, 분기 최소화, Bulk `memcpy`) | 최고 (Static), 높음 (Dynamic) |
| **코드 복잡도 / 중복** | 낮음 (초기), 확장 시 `variant` 비대화 | **중간** (Wire 실행기 1개 + 얇은 Adapter 2개) | 높음 (템플릿 코드 팽창, 빌드 시간 증가) |
| **ABI / PIMPL 호환** | 양호 | **우수** (`dss_core` 내부에 완전 은닉) | 불리 (헤더 노출 증가) |

### 3.3 과설계 및 기능 중복 지적
1. **이중 메타데이터 검증 중복:** `CTypeRegistry`에서 이미 타입/배열/문자열 길이를 검증하는데, `FinalSchema`가 다시 동일한 구조 검사를 중복 수행할 경우 초기화 비용이 증가합니다. `CTypeRegistry`의 동결(Freeze) 단계에서 XTypes 유효성을 1회 확정하고, `dds_serialization`은 검증된 불변 디스크립터를 신뢰하는 경계로 단순화하는 것이 좋습니다.
2. **`ReadField`/`WriteField` `std::variant`의 확장성 한계:** 현재는 4개 타입(`U32, U64, String, Octets`)뿐이지만, OMG XTypes 전체(bool, int8~64, uint8~64, float, double, string, wstring, sequence, array, struct, union, enum, bitmask, map)로 확장하면 `std::variant` 대안이 20개 이상으로 비대해져 컴파일 시간, 바이너리 크기, 분기 테이블 비용이 급격히 악화됩니다.

### 3.4 권장 C++17 인터페이스 예시 (핵심 경계)

```cpp
// dds_serialization/include/dds/serialization/WirePlan.h (공통 상위 모듈)
namespace dds::serialization {

enum class WireProfile : uint8_t { XCDR1_LE, XCDR1_BE, XCDR2_LE, XCDR2_BE };
enum class TrustMode   : uint8_t { LocalBasic, UntrustedStrict };

struct ByteSpan        { const uint8_t* data; size_t size; };
struct MutableByteSpan { uint8_t* data;       size_t size; };

enum class OpKind : uint8_t {
    PrimitiveScalar,   // bool, i8..i64, u8..u64, f32, f64, enum
    PrimitiveBulk,     // contiguous primitive array or sequence
    Utf8String,
    NestedStruct,
    StructSequence,
    UnionBegin,
    OptionalGuard
};

struct WireOp {
    OpKind   kind;
    uint8_t  elem_size;     // 1, 2, 4, 8
    uint8_t  elem_align;    // 1, 2, 4, 8
    uint8_t  flags;         // is_sequence, is_array, is_optional, etc.
    uint32_t slot_index;    // DSS member_slots_[slot_index] 또는 Static field index
    uint32_t member_id;     // XTypes explicit/implicit member ID
    uint32_t bound;         // max length or fixed array element count
    uint32_t sub_plan_idx;  // nested struct/union plan index
};

struct WirePlan {
    WireProfile profile;
    std::vector<WireOp> ops;
    // 중첩 플랜은 동일 WirePlanArena 내부 인덱스로 참조 (포인터 추적 최소화)
};

// DSS 내부 Adapter (src/DssCdrAdapter.cpp - dss_core 내부 은닉, friend 접근)
// 함수 포인터 콜백 없이 WirePlan::ops를 순회하며 Impl::member_slots_[op.slot_index] 직접 접근
bool serialize_dss_instance(
    const WirePlan& plan,
    const CDynamicInstance::Impl& impl,
    CdrWriter& writer) noexcept;

bool deserialize_dss_instance(
    const WirePlan& plan,
    CDynamicInstance::Impl& target_impl,
    CDynamicInstance::Impl& reusable_stage, // 호출자/TLS 재사용 stage
    CdrReader& reader,
    TrustMode trust) noexcept;

} // namespace dds::serialization
```

---

## 4. DynamicType 성능 시험 매트릭스 및 완료 판정 기준

> **주의:** 본 검토에서는 실제 코드를 빌드·실행하지 않았으므로, 성능 개선 수치나 회귀 여부를 추정하지 않습니다. 아래는 공정한 실측을 위한 필수 시험 설계입니다.

### 4.1 공정 비교 통제 변수
- **고정 조건:** 동일 머신(CPU 주파수 고정/governor performance, NUMA/코어 핀닝), 동일 컴파일러 및 플래그(예: `-O2`/`-O3`, `/O2`), 동일 스키마/데이터셋, 동일 Representation(`XCDR1_LE`), 동일 Framing(RTPS 4B 헤더 포함 여부 일치), 동일 TrustMode.
- **실행 순서:** Warm-up 반복 후, Old vs New 실행 순서를 블록 단위로 무작위화(Randomized Interleaving)하여 캐시/열 스로틀링 편향 제거.
- **정합성 선행:** 모든 벤치마크 케이스는 직렬화 → 역직렬화 왕복(Round-trip) 동등성 및 타 오픈소스 DDS(CycloneDDS/FastDDS) 디코딩 검증을 통과한 후에만 성능 수치를 유효로 인정.

### 4.2 계층별 분리 측정 및 페이로드 매트릭스

| 측정 계층 | 대상 | 측정 항목 |
| :--- | :--- | :--- |
| **L1. Raw Engine** | `dds-cdr` 저수준 primitive/buffer read-write | 순수 코어 처리량 (GB/s), 정렬/바이트스왑 비용 |
| **L2. Framework** | `dds_serialization` WirePlan + Static Traits | 공통 플랜 인터프리터 오버헤드 |
| **L3. DSS End-to-End** | `CDynamicInstance::to_cdr_buffer` / `from_cdr_buffer` / `calculate_cdr_size` | 기존 엔진(커밋 `bea16edd`) vs 신규 통합 엔진 실제 체감 성능 |

| 시나리오 축 | 필수 시험 케이스 |
| :--- | :--- |
| **페이로드 크기** | 64B, 512B, 4KiB, **64KiB**, **1MiB**, **10MiB**, 64MiB |
| **UMAA IDL 대표 타입** | ① Flat 소형 구조체(Telemetry), ② 중첩 구조체 + 문자열 다수, ③ 대용량 `sequence<octet>`/`sequence<double>` (64KiB, 1MiB, 10MiB), ④ 구조체 시퀀스(Waypoint 목록), ⑤ Optional/Union 포함 타입 |
| **연산 유형** | `calculate_cdr_size()`, `to_cdr_buffer()` (fresh vector vs reused buffer), `from_cdr_buffer()` (fresh instance vs reused instance) |
| **캐시 상태** | Cold (최초 플랜 생성 포함) vs Warm (플랜 캐시 적중) |
| **안전성 비용 분리** | `LocalBasic` vs `UntrustedStrict` (Strict 경계 검사로 인한 순수 오버헤드 별도 계측) |
| **Legacy 비교** | 표준 호환 타입(1:1 비교) vs Legacy 비표준 타입(별도 분류하여 비교) |

### 4.3 수집 지표 및 통계·완료 판정 기준 (Acceptance Gate)
- **수집 지표:** 지연시간(Median, p95, p99, Max, 단위 ns/op), 처리량(MB/s), 힙 할당 횟수(`malloc`/`new` count), 바이트 복사 횟수, Peak RSS(MiB), CPU cycles/instructions (`perf stat` 가능 시).
- **통계 방법:** 최소 1,000회 이상 반복(대용량 10MiB+는 100회 이상), 5회 이상 독립 런(run)의 Median 및 p99 분포 비교, Mann-Whitney U test 또는 부트스트랩 95% 신뢰구간으로 유의성 판정.
- **완료 판정 기준 (승인 조건):**
  1. **정합성:** 표준 XCDR1/2 케이스 100% 통과, Fault Injection(오버플로우/절단/악성 길이) 크래시·UB 0건 (ASan/UBSan 통과).
  2. **성능 무회귀 (`LocalBasic` 기준):** 기존 엔진 대비 `to_cdr_buffer` / `from_cdr_buffer` / `calculate_cdr_size`의 Median 및 p99 지연시간이 **회귀 5% 이내**(또는 동등/개선).
  3. **메모리 효율:** Reused buffer / Reused instance 경로에서 2회차 이후 힙 할당 횟수가 기존 엔진 이하이며, 10MiB/64MiB 역직렬화 시 Peak RSS가 의도된 상한(예: payload의 2.5배 이내)을 초과하지 않을 것.
  4. **Strict 모드 비용:** `UntrustedStrict` 모드의 추가 오버헤드가 `LocalBasic` 대비 사전에 합의된 범위(예: 15% 이내)로 분리 설명 가능할 것.

---

## 5. 검토 불가 항목 및 추가 필요 자료 목록

현재 발췌본만으로는 아래 항목의 정확한 위험도와 수정 범위를 확정할 수 없습니다. 소유자께서 비공개 커밋 ZIP 또는 해당 파일 발췌본을 제공해 주시면 후속 정밀 검토가 가능합니다.

1. **SHM / UDP / Key-Cond 경로의 CDR 의존성 추적**
   - **필요 파일:** `src/DssShmDataStore.cpp`, `src/DssUdpIpcAndAgent.cpp`, `src/CDynamicInstance.cpp` 내 `@key`/`@cond` 바이트 추출 함수 전체.
   - **확인 목적:** 기존 `to_cdr_buffer()`를 교체했을 때 SHM 저장 포맷 및 검색 키가 깨지는지 정확히 파악.
2. **기존 `CdrStream` 저수준 구현 및 표준 차이 확인**
   - **필요 파일:** `CdrStream` 정의/구현부 (`src/CDynamicInstance.cpp` 내 관련 라인 또는 별도 헤더).
   - **확인 목적:** 4바이트 캡슐화 헤더, 8바이트 정렬 기준(Origin 기준 vs 절대 오프셋 기준), 문자열 null terminator, trailing padding 규칙을 OMG XTypes 1.3 (Section 7.4.3 XCDR1/XCDR2)과 대조.
3. **`CDynamicInstance::Impl` 내부 구조 및 생명주기**
   - **필요 파일:** `src/CDynamicInstance.cpp` 내 `struct CDynamicInstance::Impl` 정의, 생성자/소멸자, `create()`, `member_slots_` 초기화 로직.
   - **확인 목적:** `Impl` 직접 접근 및 `reusable_stage` swap 설계의 메모리 안전성과 `shared_ptr` 트리 소유권 확인.
4. **`CTypeRegistry` 파서 및 캐시/해시 구현**
   - **필요 파일:** `src/CTypeRegistry.cpp` (XML/IDL 파서, `freeze()`, 64비트 스키마 해시 생성, `find_union_member_by_disc` 전체).
   - **확인 목적:** XTypes 메타데이터(extensibility, `@id`, union disc type) 파싱 가능 여부 및 코어 변경 필요성 판단.
5. **신규 `dds-cdr` / `dds_serialization` 실행기 구현**
   - **필요 파일:** `dds-cdr`의 `FinalPlan.cpp` (또는 `serialize_impl`/`decode_impl` 구현부) 및 `adapters/dds_cdr` 현재 코드.
   - **확인 목적:** `dds-cdr` 저수준 코어 동결 조건하에서 Bulk `ByteSpan` 및 `WireOp` 인터프리터를 상위 모듈만으로 구현 가능한지, 코어 API 보완이 필요한지 확인.