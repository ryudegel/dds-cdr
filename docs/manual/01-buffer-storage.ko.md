# 01. 버퍼 저장소와 디코딩 예산

## 1. 역할 및 상태

`dds::cdr::CdrBuffer`는 하나의 CDR 샘플을 읽거나 쓰는 바이트 저장소와 위치·정렬 원점·읽기 제한·예산을 관리한다. 기본 샘플 상한은 64MiB이다. 복사 생성/대입은 금지된다. 같은 객체를 여러 스레드에서 동시에 사용하려면 호출자가 동기화해야 한다. 활성 RAII 가드는 버퍼보다 먼저, 역순으로 소멸해야 한다.

| 상태 | 저장소 소유권 | 읽기 | 쓰기 |
|---|---|---|---|
| Owned | 버퍼 내부 `vector<uint8_t>` | 가능 | append 조건에서 가능 |
| Borrowed | 호출자 | 가능 | 불가 |

`idle()`은 읽기/쓰기 트랜잭션, 원점 가드, 읽기 제한이 없는지를 확인한다. idle 자체가 쓰기 가능을 보장하지 않는다. 쓰기에는 소유 저장소, `position()==bytes().size()`, 별도의 payload/read 제한이 없는 상태 등이 필요하다.

## 2. 저장소 API

| API | 의미와 사용 조건 |
|---|---|
| `load(value,count)` | 유효 입력 count바이트를 복사하고 커서·원점·예산을 초기화한다. idle 전용. 용량이 충분하면 재사용. count=0은 빈 출력으로 초기화. |
| `borrow_input(value,count)` | 복사하지 않고 외부 입력을 읽기 전용으로 참조한다. idle 전용. 내부 capacity까지 포함한 겹침 금지. 호출자가 교체/reset/소멸까지 입력 수명과 불변성을 보장한다. |
| `input_data()/input_size()` | 활성 샘플 전체 주소/크기. 프레이밍을 포함하며 현재 읽기 제한과 구분한다. 저장소 변경 후 이전 포인터를 사용하지 않는다. |
| `bytes()` | 소유 벡터의 const 참조. Borrowed 모드에서는 빈 벡터이므로 읽기 코드에서 활성 입력과 혼동하지 않는다. |
| `reserve_output(capacity)` | 총 용량 예약(추가 용량 아님). idle 소유 append 상태, 샘플 상한 이하. size/position은 그대로. 할당 예외 전파. |
| `exchange_output(output)` | 완성된 소유 샘플과 독립 호출자 벡터를 swap. 호출자는 이전 샘플을 받으며 버퍼는 전달받은 용량을 재사용하고 원소를 제거한다. 성공 시 기존 output 내용 폐기, 실패 시 불변. idle 소유 append 상태 전용. |
| `reset_output()` | idle 상태에서 샘플 제거, 차용 종료, 커서/원점/예산 초기화. 소유 capacity 및 설정 유지. |
| `release_storage()` | reset과 같은 상태 초기화에 더해 소유 할당을 반환. 차용 메모리는 해제하지 않는다. |
| `is_borrowed()` | 차용 모드 여부. 길이 0의 차용 입력도 true. |

실패와 예외를 구분한다. 잘못된 상태·길이는 보통 false로 보고하며 `load` 성장 및 `reserve_output`은 할당 예외를 전파할 수 있다. `load`는 확장이 필요하면 임시 벡터를 먼저 완성하고 교환하므로 할당 실패 시 기존 샘플·커서·예산을 보존한다. 유효한 내부 self-subrange는 live 원소 내에서만 허용하며 memmove로 이동한다. capacity만 존재하는 미생성 바이트는 입력이 될 수 없다.

## 3. 디코딩 예산

| 정책 | 작업량 예산 | 바이트 예산 |
|---|---|---|
| 기본 split | 1,000,000 작업 단위 | 생성자 샘플 상한(기본 64MiB) |
| `configure_decode_budgets(elements,bytes,depth)` | 콜백/멤버 작업 | primitive sequence와 문자열 payload |
| `configure_decode_limits(elements,depth)` | 콜백/멤버 및 primitive sequence 원소 수 공유 | 문자열 payload(샘플 상한) |

문자열의 바이트 예산은 인코딩된 payload 길이를 기준으로 차감하며 narrow string의 terminator도 포함한다. Primitive bulk sequence의 바이트 수에는 길이 필드 및 정렬 패딩을 포함하지 않는다. 작업량과 바이트 예산은 샘플별 누적 상한이며 모든 힙 메모리나 CPU 시간의 정확한 한도는 아니다. 고정 scalar/array 및 프레이밍과 같은 경로마다 차감 계약이 다르므로 스키마의 메모리/깊이 제한도 어댑터가 따로 적용해야 한다.

설정은 idle 상태에서만 가능하며 depth는 1~128이다. 활성 트랜잭션 및 read-limit 중첩 제한과 IDL 스키마 깊이는 다르다. 소비량이 남은 예산보다 크면 차감하지 않고 false를 반환한다. ReadTransaction은 잔여 예산을 snapshot/restore한다. load/borrow/reset은 설정값을 보존하고 잔여량을 초기화한다.

## 4. 소유권 교환과 차용 읽기 예제

[실행 소스](examples/storage_budget.cpp)는 XCDR2 LE scalar 예제이다. 직렬화 결과 4바이트를 독립 검증하고, 교환한 벡터의 수명이 유지되는 동안 차용한다. 예산 소비 실패/롤백과 차용 종료도 확인한다. 이 예제에는 RTPS Encapsulation을 붙이지 않는다. 실제 비신뢰 입력은 문자열이 없더라도 수신 경계에서 Strict 설정의 성공을 확인하는 습관을 유지한다.

Linux에서 저장소 루트 기준(외부 DDS SDK 불필요):

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iinclude docs/manual/examples/storage_budget.cpp src/*.cpp -o storage_budget
./storage_budget
```

## 5. 사용 시 주의사항

- raw pointer 입력의 실제 접근 가능 범위와 유효성은 호출자 책임이다. 버퍼의 길이/alias 검사는 임의 포인터의 유효 메모리를 검증하지 않는다.
- Basic은 유효 Unicode 전제이며 Strict는 비신뢰 입력에서 반드시 명시한다. 정책은 샘플 교체 후에도 유지된다.
- 내부 포인터는 load/reserve/exchange/reset/release 이후 이전 수명으로 접근하지 않는다. 빌드 설정과 내부 detail 헤더의 사용 계약을 지킨다.
- 외부 ReadTransaction은 성공한 개별 함수의 외부 출력까지 되돌리지 않는다. 복합 객체는 `decode_atomic` 또는 `decode_atomic_with_staging`을 사용한다.

구현: [CdrBuffer.h](../../include/dds/cdr/CdrBuffer.h), [CdrBufferStorage.cpp](../../src/CdrBufferStorage.cpp), [DecodeBudget.h](../../include/dds/cdr/detail/DecodeBudget.h). 주요 회귀시험: `test_storage`, `test_borrowed_input`, `test_output_exchange`, `test_decode_budget`, `test_allocation_rollback`.
