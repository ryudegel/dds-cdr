# dds-cdr b570d44 독립 재리뷰 결과

- 검토 기준 SHA: `b570d44bf2b3270b06e15e65c5384c793a7332e9`
- 검토 방식: 정적 검토. 컴파일·실행은 하지 않았습니다.
- 대상: `CdrBuffer.h`, `ValueCodec.h`, `DecodeBudget.h`, `UnicodeValidation.h`, `CdrBuffer.cpp`, `CdrBufferStorage.cpp`, `ValueCodec.cpp` (7개 파일)
- 라인 표기: 첨부 `Claude_Review_b570d44_1_.txt` 기준

## 결론

**재현 가능한 P0 결함은 없습니다. P1은 조건부 1건(F1)입니다.** 그 외 P2 2건, P3 1건이 있습니다. 중점 항목인 UTF 블록 carry, SWAR LE/BE, counted writer reserve, `load` 성장 실패, 예산 복원은 정적으로 결함을 찾지 못했습니다.

| ID | 심각도 | 요약 |
|----|--------|------|
| F1 | P1 (조건부) | Basic 기본값이 신뢰 경계에서 fail-open |
| F2 | P2 | 외부 트랜잭션 롤백 시 호출자 출력이 이미 변경됨 |
| F3 | P3 | publish 후 commit 순서가 경로마다 다름 |
| F4 | P2 (검증 공백) | SWAR 경로가 x86 CI에서 컴파일·실행되지 않음 |

## 결함 없음으로 판단한 항목

### UTF-8 SSE2 (`UnicodeValidation.h` L384–482)

- `cont`, `lead`, `lead3`, `lead4` 마스크와 `expected = carry | lead<<1 | lead3<<2 | lead4<<3` 계산이 맞습니다.
- carry는 연속된 낮은 비트(0b1, 0b11, 0b111)만 발생하며, 블록 이후 tail에서 모두 소비됩니다.
- `p+i+1` 오버랩 로드는 루프 조건 `size-i>=17` 안에서 범위를 벗어나지 않습니다.
- E0/ED/F0/F4 두 번째 바이트 제한과 C0/C1/F5 이상 거부가 맞습니다.
- 앞쪽 ASCII 구간에서 mixed 구간으로 넘어갈 때 carry 초기값 0이 맞습니다.

### UTF-16 SSE2 (L505–536, L572–613)

- lane7의 high surrogate는 `expected>>16`으로 carry(0b11)가 되어 다음 블록 lane0이 low surrogate인지 검사합니다.
- 루프 종료 후 carry 처리와 스칼라 tail이 맞고, `i==count`이면 false입니다.
- prefix 루프는 surrogate가 전혀 없는 블록만 건너뛰므로 pending high surrogate가 없습니다.
- BE wire 마스크(`0x00fc` / `0x00d8` / `0x00dc`)가 올바릅니다. 로드는 바이트 기반이고 typed pointer를 만들지 않습니다.

### Portable SWAR (L537–571)

- `swapped`는 wire와 host의 상대 endian이고, 마스크 `0x00f8…` / `0xf800…`는 각각 lane의 상위 바이트 위치에 정확히 대응합니다.
- zero-lane 판정은 워드 단위로 정확합니다. 이웃 lane 오탐은 있어도 surrogate를 놓치지 않습니다.
- 한 쌍이 워드 경계를 넘는 경우를 `for(;;)` 쌍 처리로 올바르게 처리합니다. `memcpy` 로드라 비정렬에 안전합니다.

### counted writer 단일 reserve (`CdrBuffer.cpp` L741–756)

- `limit`, `origin`, `gap`, `header` 산술에 언더플로가 없습니다.
- `gap` 계산은 `padding()`과 같은 정렬 규칙(XCDR2는 최대 4, XCDR1은 최대 8)입니다.
- 이 예약은 힌트일 뿐이라 정확성은 이후 `write_scalar`/`write_array`/`write_bytes`의 검사로 보장됩니다.
- `bad_alloc` 시 `WriteTransaction` 소멸자가 `pos_`와 `data_` 크기를 복원합니다. 중첩 트랜잭션에서도 안쪽만 잘립니다.
- `source` alias는 `reserve_counted_growth`와 `write_array`가 각각 거부합니다.

### `load` (`CdrBufferStorage.cpp` L1016–1036)

- self-subrange는 live 범위(`data_.size()`) 안일 때만 `memmove`합니다. 여유 capacity 영역을 가리키면 거부합니다.
- 성장 경로는 `tmp`를 만든 뒤 `swap`하므로, `bad_alloc` 시 기존 샘플·커서·예산이 모두 보존됩니다.
- 용량 이내 경로의 `assign`은 할당이 없습니다. 차용 입력에서 `load`로 전환할 때 `borrowed_`가 정상 해제됩니다.

### 예산 복원과 publication

- `ReadTransaction`의 snapshot과 restore, 중첩 commit, rollback이 맞습니다. 실패 경로에서 예산·커서·limit 스택이 복원됩니다.
- `read_primitive_sequence`는 전체 검증과 예산 차감 후 commit하고 publish합니다. publish 경로에서 `capacity` 이내라 재할당이 일어나지 않습니다.
- 성장 경로는 staging 후 `swap`합니다.

## 발견 사항

### F1 (P1, 조건부) — Basic 기본값이 신뢰 경계에서 fail-open

- **위치:** `CdrBuffer.h` L259 (`string_validation_=Basic`), L89–91, L38 (정책 인자 없는 생성자) / `ValueCodec.cpp` L1089–1096 (`read_string_impl`), L1171–1186 (`read_wstring`), L1086–1088 (`read_raw_string`)
- **위반 계약:** 헤더는 "비신뢰 네트워크 입력은 디코드 전에 Strict 필요, adapter가 명시 선택"이라고 하지만, 코드는 이를 강제하지 않습니다. 정책은 샘플 리셋 후에도 유지되므로 재사용 버퍼가 이전 정책을 이어받습니다.
- **재현 (LE, 기본 생성 버퍼):**
  - `02 00 00 00 C0 00` → `read_string`이 true를 반환하고 `s == "\xC0"`입니다.
  - `02 00 00 00 00 D8` → `read_wstring`이 true를 반환하고 `s == u"\xD800"`입니다.
  - 두 입력 모두 Strict에서는 false입니다. 상류에서 유효 Unicode를 가정하는 소비자(변환, 로그, JSON, 경로)가 영향을 받을 수 있습니다.
- **추가 사항:** `read_raw_string`은 Strict여도 UTF-8을 검증하지 않습니다. 의도된 동작이지만, 비신뢰 입력에서 이 경로를 쓰면 보호가 없습니다.
- **수정 범위:**
  - 생성자 또는 팩토리에서 정책을 필수 인자로 받습니다(`TrustedInput` / `UntrustedInput` 같은 이름).
  - Strict는 문자열 경로 비용이 있으므로 기본값을 Strict로 뒤집는 것보다 필수 인자가 안전합니다.
  - 기본 생성 시 위 두 벡터가 거부되는 테스트를 추가합니다.
  - `read_raw_string`은 비신뢰 입력용이 아님을 헤더에 명시합니다.
- **신뢰도:** 동작은 높고 심각도는 중간입니다.
- **미검증:** adapter가 항상 Strict를 설정하는지는 범위 밖입니다.

### F2 (P2) — 외부 트랜잭션 롤백 시 호출자 출력이 이미 변경됨

- **위치:** `ValueCodec.cpp` L1102–1104 (`read_string_impl`), L1190–1192 (`read_wstring`), L1143–1147 (`read_primitive_sequence`) / `ValueCodec.h` L315–317 (sequence만 경고)
- **위반 계약:** 개별 호출은 실패 시 출력 불변이지만, 외부 `ReadTransaction` 안에서 성공한 멤버의 출력은 이후 다른 멤버 실패로 롤백되지 않습니다. 현재 문서는 sequence에만 이를 경고합니다.
- **재현:** 외부 `ReadTransaction` 안에서 `read_string(a)`가 성공하고 `a`의 capacity가 충분합니다. 이어서 `read_bool`이 `02`로 실패하면 커서와 예산은 복원되지만 `a`는 새 값 그대로입니다.
- **수정 범위:** string, wstring, bool, enum, bitmask에도 같은 경고를 문서화합니다. 집합 디코드는 `decode_atomic` 또는 staging만 사용하도록 명시합니다.
- **신뢰도:** 높음. 문서·계약 수준 문제입니다.
- **미검증:** adapter가 `decode_atomic`을 일관되게 쓰는지는 범위 밖입니다.

### F3 (P3) — publish 후 commit 순서가 경로마다 다름

- **위치:** `ValueCodec.cpp` L1102–1104, L1190–1192 (publish 후 `commit`) vs L1143–1147 (`commit` 후 publish)
- **내용:** string/wstring 빠른 경로는 출력을 먼저 변경한 뒤 `tx.commit(true)`의 결과를 반환합니다. 현재는 그 시점에 commit이 실패할 수 없어 도달 불가입니다. 다만 이후 commit 조건이 추가되면 "실패 시 불변" 보장이 조용히 깨집니다.
- **수정 범위:** 순서를 통일하거나(commit은 `active_` 플래그만 바꾸므로 앞당길 수 있음) 불변식을 `assert`로 고정합니다. 몇 줄 수준입니다.
- **신뢰도:** 높음. 현재 동작 결함은 아닙니다.

### F4 (P2, 검증 공백) — SWAR 경로가 x86 CI에서 컴파일·실행되지 않음

- **위치:** `UnicodeValidation.h` L443–457 (UTF-8 SWAR), L537–571 (`valid_utf16_portable`), L608–612, L616–618 (`#undef`)
- **내용:**
  - SSE2와 portable이 매크로로 배타적입니다. 따라서 Linux/Windows x86-64 CI는 SWAR의 LE/BE 분기를 한 번도 실행하지 못합니다. 정적으로는 맞지만 런타임은 미검증입니다.
  - 두 번역 단위가 SSE2 플래그만 다르게 빌드되면 같은 이름의 inline 함수 정의가 달라져 ODR 위험이 있습니다.
- **수정 범위:**
  - `DDS_CDR_FORCE_PORTABLE` 같은 테스트 훅을 추가해 x86에서도 portable 경로를 빌드합니다.
  - 스칼라 참조 구현과 differential 테스트를 돌립니다. 조합은 endian 2종, 정렬 오프셋 0~7, 모든 lane/블록 경계에서의 surrogate 위치(유효 쌍·단독 high·단독 low), 길이 0~40입니다.
  - UTF-8도 같은 방식으로, 4바이트 시퀀스를 블록 경계 −3~+3에 배치한 케이스를 포함합니다.
- **신뢰도:** 정적 판단은 높고 런타임은 미검증입니다.

## 범위 밖 / 미검증

- 실행·컴파일은 하지 않았습니다. 경고 0건 목표 여부도 확인하지 않았습니다.
- adapter, `AggregateCodec` 등 Codec 계층과 나머지 파일은 판단하지 않았습니다.
- `write_enum`/`read_enum`의 bit_bound≤8 부호 해석(int8)과 XTypes 열거형 값 범위는 규격을 대조하지 않았습니다.
- wstring 길이 단위(옥텟)와 FEFF/FFFE·후행 NUL 거부 정책의 규격 적합성은 확인하지 않았습니다.
