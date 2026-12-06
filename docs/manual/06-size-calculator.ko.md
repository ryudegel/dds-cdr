# 06. Size Calculator와 와이어 크기

`CdrSizeCalculator(version,limit)`는 실제 데이터 버퍼를 할당하지 않고 와이어 길이와 정렬을 계산한다. 기본 limit는 64MiB. 계산기의 bool 반환은 해당 계산의 성공 여부이며 실패한 단일 호출은 기존 크기를 변경하지 않는다. 여러 호출의 원자적 계산이 필요하면 복사한 계산기에 연속 적용한 뒤 성공 시 반영한다. 실제 값의 Unicode, 범위, IDL bound, callback 동작을 검증하는 기능은 아니다.

| API | 계산 단위 및 조건 |
|---|---|
| `scalar(width)`, `array(count,width)` | 폭 1/2/4/8/16바이트. XCDR1 최대 정렬 8, XCDR2 4. 빈 배열은 패딩 없음. |
| `bytes(count)` | 패딩 없는 바이트 추가. |
| `string(length)` | UTF-8 payload 바이트 수(terminator 제외), uint32 길이 + payload + NUL. |
| `wstring(length)` | UTF-16 코드 단위 수, uint32 바이트 길이 + 2바이트 배열. NUL 제외. |
| `sequence(count,width)` | uint32 원소 개수 + primitive 배열. |
| `encapsulation()` | 빈 상태에 4바이트 프레이밍, 정렬 원점=4. |
| `finish_rtps_encapsulation()` | RTPS 종료 0~3바이트 패딩. nonzero 패딩 성공 이후 재호출 금지. |
| `sentinel()` | XCDR1 정렬된 4바이트 sentinel. |
| `enum_value(bit_bound)`, `bitmask_value(bit_bound)` | 각각 1~32, 1~64 bit_bound에 대응하는 와이어 폭. |
| `optional_xcdr2()` | XCDR2 presence 1바이트. present 본문 별도. |
| `dheader()` | XCDR2 DHEADER 크기. 본문 별도. |
| `emheader(lc)` | LC0~7 헤더; LC4는 별도 NEXTINT 포함, LC5~7의 NEXTINT는 본문에 포함. |
| `compact_emheader(fixed_length)` | 실제 writer와 동일한 LC 선택. |
| `parameter_header(id,length)` | XCDR1 short/extended PID 크기. payload 별도. |
| `sized_member_header(id)` | XCDR1 extended 또는 XCDR2 LC4 예약 헤더. |
| `ScopedOrigin` | XCDR1 멤버 본문 로컬 원점 적용/복원. 크기 자체의 Rollback 아님. |
| `size()` | 현재 누적 와이어 바이트 수. |

정렬은 `relative = size - origin`, `padding = (a - relative % a) % a`로 구하며 `a=min(width, 최대 정렬)`. 상한 확인은 곱셈 전에 나눗셈으로 검사한다. 예를 들어 프레이밍 후 1바이트 scalar, 4바이트 문자열(terminator 포함 payload 5), UInt64 두 개의 Sequence를 쓰면 실제 결과는 XCDR1 44B, XCDR2 40B이다. 마지막 RTPS 패딩이 필요한 경우 계산과 실제 writer 모두 동일한 위치에서 추가한다.

가변 멤버를 계산할 때 실제 `write_mutable_member_sized`가 선택하는 예약 헤더를 사용한다. XCDR1은 헤더를 계산한 후 `ScopedOrigin`으로 본문을 계산한다. `parameter_header`와 `sized_member_header`는 서로 대체할 수 없다. XCDR2 LC5~7은 별도 count 필드를 한 번 더 계산하지 않는다. Nonprimitive collection 및 aggregate는 5장 규칙대로 DHEADER/헤더/count/본문을 조합한다. 계산기는 스키마를 자동 순회하지 않는다.

[ sizes.cpp 실행 소스](examples/sizes.cpp)는 네 버전/순서 조합에서 실제 serialization 크기, 70,000바이트 sequence, RTPS padding, reserve 및 상한 실패를 검증한다. 대표 회귀시험 `test_size`, `test_finalize_origin`, `test_sized_member`, `test_compact_member`, `test_reused_length`. 구현 [CdrSizeCalculator.h](../../include/dds/cdr/CdrSizeCalculator.h) 및 [CdrSizeCalculator.cpp](../../src/CdrSizeCalculator.cpp).
