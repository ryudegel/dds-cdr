# 02. 정렬, Endian, Transaction 및 원자적 디코딩

## 1. 정렬과 원점

커서 `position()`과 모든 end/seek/patch 인자는 샘플 시작 기준 절대 바이트 오프셋이다. 정렬만 현재 원점에 상대적이다. 폭 `w`는 1, 2, 4, 8, 16바이트를 지원한다. 정렬값 `a`는 XCDR1에서 min(w,8), XCDR2에서 min(w,4)이며 패딩은 `(0 - (pos-origin)) & (a-1)`이다. 출력 패딩은 0으로 채운다. 읽기는 패딩을 건너뛴다. 0개 배열은 패딩도 소비하지 않는다. `write_bytes`와 `read_bytes`는 정렬을 적용하지 않는다.

예: 원점 0에서 1바이트 기록 후 8바이트 scalar를 기록하면 XCDR1은 7바이트 패딩, XCDR2는 3바이트 패딩을 추가한다. 원점을 바꿀 때는 idle 상태의 `try_reset_origin()` 또는 임시 본문의 `ScopedOrigin`을 사용한다. `reset_origin()`은 실패를 보고하지 않으므로 성공 여부가 필요하면 try 함수를 사용한다.

## 2. 기본 데이터 전송 API

| API | 매개변수와 결과 |
|---|---|
| `write_scalar(value,width)` | 유효한 host 표현 width바이트를 정렬하여 append. false 또는 할당 예외. |
| `read_scalar(value,width)` | 유효한 독립 출력 width바이트에 host 표현을 복사. 실패 시 출력과 cursor 불변. |
| `write_array(ptr,count,width)` | count개 원소, 각 width바이트. 원소별 Endian 변환. 외부 독립 입력 전용. |
| `read_array(ptr,count,width)` | 전체 정렬/길이/alias 검사 후 원소별 변환. 출력 capacity는 호출자가 보장. |
| `write_bytes(ptr,count)` | 정렬 없는 raw byte append. live 내부 self-subrange 허용. |
| `read_bytes(ptr,count)` | 정렬 없는 raw byte 읽기. 출력은 저장소와 비중첩. |
| `position()` / `remaining()` | 절대 커서 / 최내측 활성 읽기 경계까지 남은 바이트. |
| `seek(pos)` | 원점 및 활성 제한 범위 내 이동. 쓰기 가드에서는 append 위치만 허용. |
| `patch_u32(pos,value)` | 생성된 4바이트 위치에 와이어 순서로 값 기록. 이전 트랜잭션 바이트 및 읽기/차용 상태 보호. 커서 불변. |
| `set_payload_end(end)` | idle에서 현재 payload 끝 축소. 기존 끝 확대 불가. |
| `push_read_limit(end)` / `pop_read_limit()` | 현재 위치부터 절대 end까지 읽기 제한. 가드가 보호하는 floor 아래로 pop 불가. push는 할당 예외 가능. |

쓰기 전에는 소유 저장소, append 위치, 읽기 제한 없음, 샘플 상한을 검사한다. 읽기 전에는 깊이·정렬·범위·alias를 확인한다. 잘못된 raw pointer 자체를 탐지하는 API는 아니므로 접근 가능 범위를 호출자가 보장해야 한다. `count*width`는 호출 측에서 overflow 없이 검증한다. CdrBuffer의 low-level array/scalar는 타입 의미 검증(예: bool 0/1)을 하지 않으므로 ValueCodec을 사용한다.

## 3. 구현 및 성능 설계

호스트/와이어 순서가 같으면 memcpy 또는 vector insert를 사용한다. 순서가 다르면 2/4/8/16바이트 원소별 변환을 적용한다. 비정렬 주소는 memcpy로 live 정수 객체에 가져와 변환하며 typed pointer로 wire를 역참조하지 않는다. 폭 4는 64비트에 두 원소를 묶은 뒤 두 원소 순서를 복원하고, 폭 16은 두 64비트 부분의 순서까지 교환한다. 16KiB 이상 데이터의 성장 또는 swapped 경로는 4KiB 스택 청크 helper를 사용할 수 있다. native 무패딩 append는 zero-init을 피한다. 단일 예약은 길이 필드 자체가 성장하는 경우에만 호출되며, 전체 패딩/상한/alias를 재할당 전에 검사한다. 성능 선택은 검증된 Linux 측정에 근거하며 모든 CPU에 동일한 이득을 보장하지 않는다.

## 4. RAII 가드 계약

| 가드 | 생성 및 사용 | 소멸/실패 |
|---|---|---|
| `ReadTransaction(b)` | 스트림 상태 및 잔여 budget snapshot. `depth_valid()` 확인. | 미commit 시 cursor, origin, payload end, limit depth, budget 복원. 외부 데이터는 복원하지 않음. |
| `WriteTransaction(b)` | 소유 append 위치, 깊이 등 검사. `valid()` 필수. | 미commit 시 append 범위 제거 및 cursor/origin 복원. capacity는 남을 수 있음. |
| `ScopedOrigin(b)` | 현재 cursor를 임시 정렬 원점으로 사용. | 이전 원점 복원. |
| `ScopedReadLimit(b,end)` | 현재 위치부터 end까지 읽기 제한. `valid()` 확인, 할당 예외 가능. | 활성 제한 및 이전 floor 복원. |

가드는 버퍼보다 먼저, 생성의 역순으로 소멸한다. `commit(success)`는 성공 및 중첩 깊이/가드 조건이 충족되어야 true이다. 내부 가드가 살아 있는 상태로 상위 commit하지 않는다. commit은 rollback 해제이며 가드의 depth/floor 정리는 소멸 시 수행된다. 콜백은 보호 범위 이전에 patch하거나 입력을 재바인딩하지 않는다.

## 5. 외부 객체 원자적 갱신

외부 ReadTransaction이 stream을 복원하더라도 이미 성공한 개별 read가 변경한 외부 객체까지 원복하지 않는다. 여러 멤버의 복합 해석은 `decode_atomic(destination,decoder)`를 사용한다. 템플릿 T는 독립적인 소유 객체이고 noexcept swap을 제공해야 한다. decoder는 `(CdrBuffer&, T&) -> bool` 형식으로 staging만 변경한다. 성공한 stream commit 후 swap이 발생한다. `decode_atomic_with_staging(destination,staging,decoder)`는 staging 저장소를 재사용하며 성공 시 staging에 이전 destination이 들어간다. 실패 시 staging은 변경될 수 있으나 destination과 stream은 유지된다. 두 객체 자체와 모든 간접 할당은 서로 및 입력 저장소와 비중첩이어야 한다. 최상위 idle 상태에서만 사용한다. 콜백의 외부 부작용은 복원되지 않는다.

비신뢰 입력은 매 수신 경계에서 Strict 설정 성공을 확인한다. 외부 스키마 깊이/메모리 상한도 별도로 검사한다.

## 6. 실제 실행 예제

[transactions.cpp](examples/transactions.cpp)는 XCDR1/2 LE/BE의 정렬 길이, 잘린 복합 입력의 destination/stream 보존, 정상 재시도와 append rollback을 확인한다. Encapsulation 없는 본문 예제이다.

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iinclude docs/manual/examples/transactions.cpp src/*.cpp -o transactions
./transactions
```

구현: [CdrBuffer.h](../../include/dds/cdr/CdrBuffer.h), [CdrBuffer.cpp](../../src/CdrBuffer.cpp). 시험: test_buffer, test_stability, test_bulk_append, test_decode_budget, test_allocation_rollback. 관련 계약: [DECODE_CONTRACTS](../integration/DECODE_CONTRACTS.md).
