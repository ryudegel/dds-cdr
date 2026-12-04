# dds-cdr 독립 코드 리뷰

2026-12-04 기준 `main`의 `914176107bc616c0656f5723b5d78a33bb1d09aa`를 검토했다. DynamicType 어댑터가 호출할 CDR 공개 API, XCDR1/2 인코딩과 디코딩, 정상 샘플의 왕복 동작을 중심으로 살폈다. 가장 우선할 문제는 XCDR2 비원시 맵의 실제 상호운용 실패다. [검토한 커밋](https://github.com/ryudegel/dds-cdr/tree/914176107bc616c0656f5723b5d78a33bb1d09aa)

## 1. P1 · XCDR2 비원시 맵을 Fast-CDR 2.3.2와 양방향으로 교환할 수 없다

`CollectionCodec::write`와 `read_body`는 비원시 맵에서 DHEADER 다음에 첫 번째 키를 바로 기록하거나 읽는다. eProsima Fast-CDR 2.3.2의 `std::map<uint32_t, std::string>` 코덱은 같은 위치에 4바이트 원소 수를 기록하거나 읽는다. 저장소가 명시적으로 따르는 DDS-XTypes 1.3 규칙 (15) 인쇄본에는 원소 수가 빠져 있다. OMG는 DDSXTY14-72에서 이를 정정했다. 1.3 인쇄본을 따른다는 설명은 코드와 일치하지만, 이 형식을 사용하는 어댑터는 확인한 Fast-CDR 버전과 데이터를 교환할 수 없다. [dds-cdr 쓰기·읽기](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/CollectionCodec.cpp#L10-L40) · [Fast-CDR 2.3.2 쓰기](https://github.com/eProsima/Fast-CDR/blob/v2.3.2/include/fastcdr/Cdr.h#L833-L862) · [Fast-CDR 2.3.2 읽기](https://github.com/eProsima/Fast-CDR/blob/v2.3.2/include/fastcdr/Cdr.h#L1977-L2011) · [OMG 이슈](https://issues.omg.org/issues/spec/DDS-XTypes?view=CLOSED#issue-DDSXTY14-72)

아래는 캡슐화 헤더를 제외한 맵 전체 바이트다. 각 라이브러리는 자기 출력을 읽어 원래 맵과 일치했고 입력도 정확히 소진했다. 같은 검사를 상대 라이브러리 출력에 적용하면 네 조합 모두 양방향에서 실패했다.

| 맵 | 바이트 순서 | dds-cdr | Fast-CDR 2.3.2 |
|---|---|---|---|
| 빈 맵 | LE | `00000000` | `04000000 00000000` |
| 빈 맵 | BE | `00000000` | `00000004 00000000` |
| `{7: "A"}` | LE | `0a000000 07000000 02000000 4100` | `0e000000 01000000 07000000 02000000 4100` |
| `{7: "A"}` | BE | `0000000a 00000007 00000002 4100` | `0000000e 00000001 00000007 00000002 4100` |

**조치와 회귀시험.** 제품에서 지원할 맵 형식을 명시하고 위 네 조합을 양방향 호환성 시험에 포함한다. 기존 형식으로 저장된 샘플이 있다면 읽기 정책도 명시해야 한다. 원소 수와 첫 키가 모두 32비트 값일 수 있어 자동 판별에 의존하기 어렵다. **확신도 높음.** 두 라이브러리를 빌드해 직접 확인했다.

## 2. P1 · Mutable union의 선택 분기를 재직렬화하면 MU가 사라진다

`AggregateCodec::write_mutable_union`은 판별자에 MU(must understand)를 설정하고, 선택된 분기를 기록할 때는 `false`를 고정 전달한다. 공개 `UnionSelector`로 전달할 수 있는 값은 분기 ID와 코덱뿐이다. 반면 reader와 기존 테스트는 선택된 분기의 MU가 참인 표본을 지원한다. 동적 스키마가 해당 분기의 MU를 보존해야 하는 경우, 이 고수준 API를 통해 재직렬화하면 수신자가 모르는 분기를 건너뛸 수 있게 된다. [쓰기 경로](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/AggregateCodec.cpp#L148-L158) · [기존 reader 시험](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/tests/test_mutable_union.cpp#L53-L62) · [DDS-XTypes 1.3 §7.2.2.4.4.4.6](https://www.omg.org/spec/DDS-XTypes/1.3/PDF#page=60)

**확인과 회귀시험.** 고수준 writer로 ID 5인 분기를 직렬화하고 멤버 헤더를 읽었다. XCDR1/2와 LE/BE 네 조합 모두 판별자의 MU는 1, 선택 분기의 MU는 0이었다. 회귀시험에는 송신 스키마의 MU가 참인 경우와 거짓인 경우를 모두 넣고, 분기를 모르는 reader가 표식을 구별하는지 확인한다. **확신도 높음.** 플래그 손실은 코드와 실행으로 확인했다. 제품 영향은 지원하려는 스키마에 따라 달라진다.

## 3. P2 · XCDR2 APPENDABLE에서 같은 깊이 설정으로 쓰기는 성공하고 읽기는 실패한다

`configure_decode_limits(32, 1)`에서 `uint32_t` 하나가 든 APPENDABLE 구조체를 쓰면 성공한다. 같은 설정으로 자기 출력을 읽으면 실패하고, 깊이를 2로 올리면 같은 바이트가 정상적으로 읽힌다. 쓰기는 DHEADER를 현재 트랜잭션에서 처리한다. 읽기는 `AggregateCodec::read`가 연 트랜잭션 안에서 `Xcdr2Codec::read_delimited`가 트랜잭션을 한 번 더 연다. 내부 트랜잭션도 깊이에 포함한다는 설계가 있으므로 이 결과는 스키마 깊이를 설정값으로 사용하는 어댑터에서 특히 중요하다. [aggregate 쓰기·읽기](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/AggregateCodec.cpp#L9-L27) · [DHEADER 읽기](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/Xcdr2Codec.cpp#L16-L22) · [깊이 계약](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/ARCHITECTURE.md#mutable-union-reader-contract)

**조치와 회귀시험.** 깊이가 스키마 중첩을 뜻해야 한다면 단순 헤더를 별도로 과금하는 부분을 조정한다. 내부 작업 깊이로 유지한다면 어댑터가 허용할 최대 중첩 구조를 같은 설정으로 읽고 쓸 수 있는지 시험한다. **확신도 높음.** LE와 BE에서 같은 결과를 확인했다.

## 4. P2 · 문자열 writer가 UTF 인코딩이 성립하지 않는 값도 정상 기록한다

`write_string`은 길이와 내부 NUL을 검사하고 나머지 바이트를 그대로 쓴다. `write_wstring`은 UTF-16 코드 유닛 수를 확인한 뒤 그대로 쓴다. UTF-8에서 단독으로 쓸 수 없는 바이트 하나와 짝이 없는 UTF-16 상위 서로게이트 하나를 각각 입력하면 두 API 모두 성공한다. DDS-XTypes 1.3 §7.4.1.1.2가 요구하는 UTF-8/UTF-16 문자열로 교환할 수 없는 결과다. 저장소의 적합성 문서에도 Unicode 유효성은 미검증으로 기재되어 있다. [문자열 쓰기](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/ValueCodec.cpp#L18-L25) · [와이드 문자열 쓰기](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/ValueCodec.cpp#L64-L69) · [DDS-XTypes 1.3 §7.4.1.1.2](https://www.omg.org/spec/DDS-XTypes/1.3/PDF#page=137)

**조치와 회귀시험.** 어댑터나 코덱 중 어디에서 유효성을 보장할지 정한다. 정상 한글, 정상 서로게이트 쌍, 단독 서로게이트와 불완전한 UTF-8 입력을 같은 경계에서 시험한다. **확신도 높음.** XCDR1/2와 LE/BE에서 writer의 동작을 확인했다.

## 추가 관찰과 검증 범위

- RTPS 옵션의 마지막 바이트가 `0x02`일 때 받아들이는 샘플을 `0x06`으로 바꾸면 거부했다. 하위 두 비트가 가리키는 패딩은 양쪽 모두 2바이트다. 현 코드는 다른 옵션 비트가 켜진 샘플을 일괄 거부한다. 실제 배포 상대가 그 비트를 사용하는지는 확인하지 않았으므로 별도의 호환 정책으로 남긴다. [옵션 검사](https://github.com/ryudegel/dds-cdr/blob/914176107bc616c0656f5723b5d78a33bb1d09aa/src/Encapsulation.cpp#L11-L15) · [DDS-XTypes 1.3 §7.6.3.1.2](https://www.omg.org/spec/DDS-XTypes/1.3/PDF#page=232)
- 로컬에서는 GitHub에서 받은 소스의 Git blob 해시를 고정 커밋의 트리와 대조했다. CMake가 설치되어 있지 않아 Linux x86-64에서 GCC 14.2, C++17로 직접 빌드했다. 기존 기능 테스트 17개가 모두 통과했다. 같은 커밋의 GitHub Actions에서도 Ubuntu, Windows, ASan/UBSan, 기준 버전 비교 작업이 성공했다. [CI 실행](https://github.com/ryudegel/dds-cdr/actions/runs/47313824770)
- 벤더 시험 대상은 eProsima Fast-CDR 2.3.2의 맵 코덱이다. DDS 미들웨어 간 네트워크 전송, 실제 빅엔디언 CPU, 기존 DSS DynamicType API와의 바이트 호환, UMAA 샘플의 제품 성능은 이번 검증 범위 밖이다. [검토한 Fast-CDR 버전](https://github.com/eProsima/Fast-CDR/tree/v2.3.2)