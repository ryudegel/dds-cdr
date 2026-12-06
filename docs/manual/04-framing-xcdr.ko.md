# 04. Encapsulation 및 XCDR1/2 헤더

## 1. 샘플 프레이밍 선택

`Encapsulation`은 버전, Endianness, Encoding 및 RTPS 후행 padding 길이를 전달하는 값 객체이다. 이 엔진의 두 WireContext는 모두 4바이트 헤더를 사용한다. `XTYPES`는 OMG DDS-XTypes 1.3 Table 39의 식별자 뒤에 0인 옵션 2바이트를 붙이는 엔진 프로파일이며, 표준의 독립적인 2바이트 ENC_HEADER 그 자체가 아니다. RTPS는 Table 60의 식별자 및 옵션을 사용한다. 수신자가 컨텍스트를 명시해야 하며 자동 추측하지 않는다.

| Encoding | RTPS BE/LE ID | XTYPES BE/LE ID |
|---|---|---|
| XCDR1 PLAIN | 0000 / 0001 | 0000 / 0001 |
| XCDR1 PARAMETER_LIST | 0002 / 0003 | 0002 / 0003 |
| XCDR2 PLAIN | 0006 / 0007 | 0010 / 0011 |
| XCDR2 DELIMITED | 0008 / 0009 | 0014 / 0015 |
| XCDR2 PARAMETER_LIST | 000A / 000B | 0012 / 0013 |

`inspect_encapsulation(data,size,context,out[,policy])`는 읽기 가능한 전체 샘플을 검사하며 변경하지 않는다. 성공 결과를 바탕으로 일치하는 버전과 Endian의 CdrBuffer를 준비한다. `read_encapsulation`은 기존 설정을 자동 변경하지 않는다. 출력은 입력 범위와 겹치면 안 된다. 실패 시 결과와 스트림 상태를 보존한다. 비신뢰 입력의 ValueCodec Unicode 검사는 별도로 Strict를 설정해야 한다.

| API | 계약 |
|---|---|
| write_encapsulation | 샘플 시작에 헤더 4바이트를 기록하고 정렬 원점을 4로 이동한다. 쓰기 트랜잭션 내에서 사용 가능, 멤버 원점 가드 내에서는 금지. |
| finish_rtps_encapsulation | 모든 본문 기록 및 쓰기 가드 종료 후 호출. 0~3바이트의 0 패딩을 추가하고 옵션 하위 2비트를 갱신한다. XTYPES 프레이밍에 호출하지 않는다. |
| read_encapsulation | 샘플 시작에서 검사하고 커서/원점을 4로 이동한다. 후행 RTPS 패딩을 payload 읽기 범위에서 제외한다. 읽기 트랜잭션 내에서 가능하나 외부 출력 복원은 staging 책임이다. |
| RtpsOptionsPolicy::IGNORE_UNASSIGNED | 식별된 호환 요구에서만 명시한다. 미할당 RTPS 옵션 비트를 허용해도 길이, 패딩 범위, ID 검사 등은 유지한다. XTYPES 옵션은 항상 0이어야 한다. |

RTPS 종료 API는 0이 아닌 패딩이 이미 기록된 헤더를 거부한다. 패딩이 0인 경우 헤더만으로 종료 처리 여부를 판별할 수 없으므로 애플리케이션이 종료 순서를 관리한다. RTPS 후행 패딩 길이는 CDR 본문 내부 alignment padding과 다르다.

## 2. XCDR1 파라미터 헤더

`write_parameter_header(b,id,mu,length)`는 XCDR1에서 ID가 0x3f00 이하이고 본문 길이가 65535 이하일 때 short 헤더(4바이트)를 선택한다. 그 외에는 PID_EXTENDED(0x7f01), slength=8, 확장 ID/flags 및 32비트 길이를 기록한다. ID 0x0fffffff 이상은 거부된다. 길이 필드는 본문 바이트 수이며 다음 헤더의 정렬 패딩과 혼동하지 않는다. 단순 헤더 API가 본문을 자동 기록하거나 그 길이를 검증하지는 않는다. 복합 쓰기는 외부 WriteTransaction을 사용한다.

`write_sentinel`은 PID_SENTINEL과 길이 0을 기록한다. `read_parameter_header`는 읽을 수 있는 헤더를 찾아 `ParameterHeader`를 반환한다. `end`는 현재 본문의 끝 절대 오프셋이다. 헤더만 읽고 본문 시작에 위치하므로, 상위 디코더가 읽기 경계 및 멤버 원점을 관리해야 한다. 종료 표지는 `sentinel`로 식별한다. 잘린 헤더/본문, 부적합 확장 길이, 알 수 없는 필수 구현 전용 헤더 등은 실패한다. 무시한 헤더도 작업량 예산에 포함한다.

XTypes 1.3 §7.4.1.2.1 Figure 24의 인정되는 PID_EXTENDED는 slength가 정확히 8이어야 한다. 확장 헤더의 MU는 member flags에서 읽으며 외부 PID의 MU와 다르다. OPENDDS_LEGACY_USER_TYPE은 식별된 레거시 사용자 타입의 명시적인 수신 정책으로만 선택한다. 알 수 없는 멤버를 필수로 판단하는 보수적 정책이 적용될 수 있다. 일반 discovery PID 호환을 뜻하지 않는다.

`write_plain_header` 및 `read_plain_header`는 XCDR1 RTPS PLAIN에 한정된 편의 API이다. `read_plain_header`의 옵션 정책 오버로드 역시 버퍼 설정과 프레이밍 일치를 요구한다.

## 3. XCDR2 DHEADER

`begin_delimited(b,marker)`가 정렬된 32비트 자리표시자를 기록한다. 본문을 쓴 후 `end_delimited(b,marker)`를 호출하면 본문 길이(헤더 자체 제외)를 패치한다. marker는 절대 위치이고 현재 쓰기 트랜잭션의 패치 가능 범위 내에 있어야 한다. 전체 쓰기를 하나의 외부 트랜잭션으로 묶고 잘못된 marker를 전달하지 않는다.

`read_delimited(b,end)`는 길이가 현재 읽기 범위에 들어가는지 검사하여 끝 위치를 반환한다. 별도의 read-limit을 자동으로 설정하지 않는다. 상위 Aggregate/Collection 코덱은 내부 읽기 helper와 멤버 경계를 사용한다. 외부 호출에서는 schema에 따라 본문 해석 및 read-limit을 관리한다.

## 4. XCDR2 EMHEADER

bit31은 MU, bit28~30은 LC, bit0~27은 ID이다. `compact_length_code(length)`는 고정 크기 1/2/4/8에 각각 LC0/1/2/3을 반환하고 나머지는 LC4이다.

| LC | 멤버 본문 크기 | 읽기 성공 후 커서 |
|---:|---|---|
| 0~3 | 1 / 2 / 4 / 8바이트 | 고정 본문 시작 |
| 4 | 별도 NEXTINT 값(바이트 수) | NEXTINT 다음 본문 시작 |
| 5 | 4 + NEXTINT × 1 | NEXTINT 시작 |
| 6 | 4 + NEXTINT × 4 | NEXTINT 시작 |
| 7 | 4 + NEXTINT × 8 | NEXTINT 시작 |

LC5~7의 NEXTINT는 본문에 포함되며 `read_member_header`는 이를 검사한 뒤 원래 위치로 되돌린다. `write_member_header`의 length 인자는 LC4에서만 기록된다. LC5~7의 NEXTINT는 호출자가 schema와 일치하도록 본문에서 기록해야 한다. 길이와 본문 범위, MU 및 미지원 멤버 해석은 상위 코덱의 책임과 함께 고려한다. `MemberHeader::end`는 검증된 범위의 끝 절대 위치이며, 읽기 함수 자체가 멤버를 건너뛰지는 않는다.

## 5. XCDR1 tail 호환 정책

`Xcdr1CompatOptions`는 헤더 프로파일과 명시적 padded-length 허용 여부를 구분한다. `Xcdr1MemberTail::APPENDABLE`은 스키마에 근거하여 알려지지 않은 멤버 내부 확장 바이트를 건너뛸 수 있다. EXACT는 전체 소비를 요구하며, padded-length 옵션을 명시한 XCDR1에서만 남은 바이트가 정확한 4바이트 alignment padding이고 모두 0인 경우 허용한다. XCDR2에는 이 레거시 완화를 적용하지 않는다. 내부 `detail/Xcdr1Compat.h`는 소비자 API가 아니다.

## 6. 실행 예제

[framing.cpp](examples/framing.cpp)는 20개 지원 프레이밍 조합에서 독립적인 기대 헤더와 RTPS 패딩 처리를 검증한다. 추가로 XCDR1 short/extended/sentinel과 XCDR2 DHEADER/LC0~7을 양 Endian에서 쓰고 읽는다. 잘린 헤더와 LC 길이 초과 시 cursor와 외부 출력 보존도 검사한다. 이는 엔진 내부 시험이며 실제 DDS 벤더 간 전송 시험은 아니다.

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -Iinclude docs/manual/examples/framing.cpp src/*.cpp -o framing
./framing
```

관련 소스: [Encapsulation.h](../../include/dds/cdr/Encapsulation.h), [Xcdr1Codec.h](../../include/dds/cdr/Xcdr1Codec.h), [Xcdr2Codec.h](../../include/dds/cdr/Xcdr2Codec.h). 표준 참조는 R26-08에서 확인한 OMG DDS-XTypes 1.3 formal/2020-02-04 및 기존 계약을 따른다. 실제 벤더/플랫폼 호환성은 별도 검증 항목이다.
