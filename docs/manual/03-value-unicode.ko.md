# 03. ValueCodec 및 Unicode

`ValueCodec`은 `CdrBuffer`의 정렬·Endian·Transaction 기능을 이용하는 정적 값 코덱이다. 타입 정보나 IDL 스키마, DDS 송수신은 관리하지 않는다. 아래 함수는 모두 `bool` 성공 여부를 반환하며, `false`와 할당/콜백 예외를 구분해야 한다. 버퍼와 입력/출력의 수명·독립 범위는 호출자가 보장한다. 외부 복합 값 전체의 원자적 갱신에는 02장의 staging API를 사용한다.

## 1. 기본 값 API

| 함수 쌍 | 입력/출력 및 와이어 계약 |
|---|---|
| `write_bool/read_bool` | `bool`, 1바이트 0/1. 그 외 와이어 값은 거부한다. |
| `write_enum/read_enum` | `int32_t`, `bit_bound` 1~32. 1~8/9~16/17~32에 각각 signed 1/2/4바이트를 선택한다. 쓰기는 선택된 저장 폭의 범위를 확인하고 읽기는 부호 확장한다. 열거 상수 존재 여부나 별도의 스키마 제한은 호출자가 확인한다. |
| `write_bitmask/read_bitmask` | `uint64_t`, `bit_bound` 1~64. 1/2/4/8바이트 중 최소 저장 폭을 사용한다. 쓰기는 선언된 비트 범위 밖의 값을 거부하며, 읽기는 DDS-XTypes 1.3 Table 33에 따라 미사용 상위 비트를 제거한다. |
| `write_float128/read_float128` | `Float128 = std::array<uint8_t,16>`. canonical MSB-first IEEE binary128 비트 표현. 수치 변환이나 호스트 `long double` ABI에 의존하지 않는다. |
| `write_float128_array/read_float128_array` | 동일 canonical 값 count개, 길이 prefix 없음. 출력은 독립적으로 쓰기 가능한 count개 객체여야 한다. |
| `write_alias/read_alias` | 실제 타입의 `bool (*)(CdrBuffer&, void*)` 콜백과 호출자 context. 별도 와이어 alias 헤더가 없다. NULL 콜백은 거부한다. 스트림 롤백과 외부 콜백 데이터의 롤백은 다르다. |

`Float128`의 16바이트 배열은 항상 BE 비트 순서이므로 LE wire에서 원소별로 뒤집는다. 일반 primitive 폭 16의 데이터는 host-order 바이트라는 점에서 다르다. 호스트 수치 타입을 `Float128`으로 직접 캐스팅하지 않는다.

## 2. 문자열 API와 길이 단위

| 함수 쌍 | bound 단위 | uint32 와이어 길이 | 데이터 |
|---|---|---|---|
| `write_string/read_string` | UTF-8 바이트 (종결 NUL 제외) | 바이트 + 1 | 본문 및 마지막 NUL. 내장 NUL 금지 |
| `write_wstring/read_wstring` | UTF-16 코드 단위 | 코드 단위 × 2 | 와이어 Endian의 2바이트 단위. BOM/종결 NUL을 붙이지 않음 |
| `write_raw_string/read_raw_string` | 바이트 (종결 NUL 제외) | 바이트 + 1 | XCDR1 레거시 octet 호환 전용. XCDR2 거부 |

예: `u8"한A"`는 UTF-8 4바이트이므로 bound 4 이상, 와이어 길이 5이다. `u"한A"`는 2코드 단위이므로 bound 2 이상, 와이어 길이 4이다. 보충 평면 문자 U+1F600은 UTF-16 코드 단위 두 개이다. IDL bound의 스키마 해석은 어댑터가 담당한다. 좁은 문자열은 빈 문자열에도 길이 1과 NUL을 기록하며 wide는 길이 0을 사용한다. wide 선두 FEFF/FFFE와 끝 NUL은 marker 정책으로 거부한다. 중간 NUL과 FEFF는 wide 데이터로 허용한다.

### 신뢰 경계와 내부 검증

- Basic(기본): 길이, Bound, terminator/marker, 범위, 예산, alias는 검사하나 Unicode scalar encoding 유효성은 호출자 전제이다.
- Strict: 위 조건에 UTF-8 overlong, 고립 continuation, surrogate 및 U+10FFFF 초과 등 인코딩 검증을 추가한다. Unicode 정규화, 언어 제한, 보안 식별자 비교는 하지 않는다.
- 외부 비신뢰 입력에서는 매 수신 경계에 `set_string_validation(StringValidation::Strict)`의 성공을 확인하고 실패 시 디코딩하지 않는다. `raw_string`은 명시적 레거시 octet 정책에 한정되며 Strict의 대체가 아니다.

내부 `detail/UnicodeValidation.h`의 SSE2 경로는 ASCII prefix를 16바이트씩, 혼합 UTF-8은 lead/continuation 위치 마스크로 검증한다. 블록 경계 carry와 E0/ED/F0/F4의 두 번째 바이트 범위를 확인한다. UTF-16은 surrogate 없는 8단위 블록을 건너뛰고 High 뒤의 Low 위치를 두 비트 이동한 movemask로 검사한다. Portable은 UTF-8 ASCII prefix를 64비트 단위로 검사하고 나머지를 scalar로 처리하며, UTF-16은 4단위 SWAR와 쌍 검사를 결합한다. 유효한 범위를 넘겨 읽지 않도록 잔여 길이를 확인한다. 동일 프로그램의 모든 해당 번역 단위는 SIMD 설정이 일치해야 한다. native ARM64/BE 성능은 아직 검증되지 않았다.

## 3. Primitive 배열과 sequence

| 함수 쌍 | 파라미터 및 결과 |
|---|---|
| `write_primitive_array/read_primitive_array` | 포인터, count(원소 수), width(1/2/4/8/16바이트). prefix 없음. count×width의 유효 host-order 범위. |
| `write_primitive_sequence/read_primitive_sequence` | 위 폭과 count prefix. bound는 최대 원소 수. reader는 `vector<uint8_t>`에 host-order 바이트를 반환한다. |

배열/sequence 원소의 실제 스키마 의미는 호출자가 정한다. bool 등의 값별 검증이 필요한 경우 개별 ValueCodec을 사용한다. 길이 및 전체 정렬 범위는 복사 전에 검증된다. 빈 배열은 패딩 없이 처리된다. 빈 sequence는 4바이트 count=0을 갖는다. 바이트 벡터를 임의의 `T*`로 캐스팅하지 않고 실제 `T` 객체에 `memcpy`하여 사용한다.

## 4. 예외 및 성능

단일 값 읽기의 실패 시 목적지 보존을 위해 범위·alias·예산을 먼저 검증한다. 문자열/sequence 성장 시 임시 객체를 완성하고 커밋 후 swap한다. 문자열의 재사용 경로는 잠재적 예외가 있는 assign/resize 동안 Transaction을 유지한다. 바이트 벡터의 capacity 내 복사는 예외가 없는 경로이다. 새 문자열/sequence 기록 시 길이 필드도 성장해야 하는 조건에서는 R26-05 선예약을 시도한다. Basic과 Strict는 동일 wire를 생성하되 입력 허용 범위가 다르다. 예외가 나거나 외부 Transaction이 실패할 때 이미 성공한 다른 개별 읽기 출력까지 복원되는 것은 아니다.

## 5. 실행 예제

[values.cpp](examples/values.cpp)는 4개 XCDR1/2 LE/BE 조합에서 UTF-8 및 UTF-16, enum/bitmask/bool, binary128, 70,000바이트 primitive sequence, 잘린 입력의 목적지 및 커서 보존, Basic/Strict의 잘못된 UTF-8 처리 차이를 검증한다. 이 예제는 DDS encapsulation 없이 core value wire만 시험한다. 실제 제품/UMAA 상호운용 검증은 별도이다.

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iinclude docs/manual/examples/values.cpp src/*.cpp -o values
./values
```

관련 구현: [ValueCodec.h](../../include/dds/cdr/ValueCodec.h), [ValueCodec.cpp](../../src/ValueCodec.cpp), [UnicodeValidation.h](../../include/dds/cdr/detail/UnicodeValidation.h). 관련 시험: `test_value`, `test_utf8_scalar`, `test_utf16_scalar`, `test_bulk_append`, `test_allocation_rollback`, `test_large_payload`.
