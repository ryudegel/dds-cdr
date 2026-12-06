# 05. Collection, Aggregate, Union 및 Optional

## 1. 스키마와 코어의 책임

코어는 IDL을 해석하거나 DynamicType 객체를 생성하지 않는다. 어댑터가 타입, 확장성, 멤버 ID, MU, bound, 활성 union branch 및 호환 정책을 결정한 뒤 콜백으로 값 코덱을 호출한다. 모든 콜백은 동기적으로 실행된다. 콜백의 `void* ctx`는 호출자가 소유하며 타입/수명이 유효해야 한다. `false` 또는 예외는 스트림 트랜잭션을 되돌리지만 이미 변경한 ctx나 외부 객체를 복원하지는 않는다. 읽기 결과 전체는 `decode_atomic` 또는 `decode_atomic_with_staging`으로 반영한다. 콜백은 가드를 반환 후까지 유지하지 않으며 버퍼/입력 저장소를 교체하지 않는다.

## 2. CollectionCodec

| 형식 | XCDR1 / XCDR2 primitive | XCDR2 nonprimitive |
|---|---|---|
| ARRAY | 고정 개수 본문 | DHEADER + 본문 |
| SEQUENCE | uint32 count + 본문 | DHEADER + count + 본문 |
| MAP | uint32 count + key/value 쌍 | DHEADER + 쌍(printed) 또는 DHEADER + count + 쌍(COUNTED) |

Primitive Map은 key와 value 모두 primitive인 경우다. `map<string,int32>`는 nonprimitive다. `XTYPES_1_3_PRINTED`가 기존 기본이고 `COUNTED`는 별도 호환 정책이다. OMG XTypes 1.3 7.4.3.5.3 Rules 14–16 및 DDSXTY14-72에 대한 기존 검토에 근거하며, 임의로 자동 추론하거나 기본값을 변경하지 않는다. [프레이밍 계약](04-framing-xcdr.ko.md) 참조.

| API | 매개변수 및 결과 |
|---|---|
| `write(b,kind,primitive,count,bound,fn,ctx[,profile])` | 원소 수 count, 상한 bound, 각 원소/쌍당 `fn(b,i,ctx)` 호출. ARRAY는 count를 와이어에 쓰지 않는다. |
| `read(b,kind,primitive,array_count,bound,fn,ctx,count[,profile[,min_element_bytes]])` | ARRAY의 고정 개수, bound, 콜백, 성공 시 갱신되는 count. min_element_bytes는 패딩 제외 보수적 하한, 0 허용. |

count는 uint32 한계와 bound를 확인한다. 읽기는 작업량 예산을 소비하며 최소 바이트를 나눗셈으로 검사한다. counted 반복은 0바이트 원소(빈 FINAL 등)를 허용하지만 역방향 커서 이동은 금지한다. delimited Map은 양수 진행이 필요하고 본문 경계를 정확히 소진한다. Primitive 배열/Sequence는 콜백 대신 `ValueCodec` bulk 경로를 사용하면 더 효율적이다(3장).

## 3. AggregateCodec 구조체

| 확장성 | XCDR1 | XCDR2 |
|---|---|---|
| FINAL | 평문 본문 | 평문 본문 |
| APPENDABLE | 평문 본문, 스키마 경계는 호출자 관리 | DHEADER 본문, 알려진 접두 필드 이후 꼬리 skip |
| MUTABLE | PID 멤버 목록 + sentinel | DHEADER + EMHEADER 멤버 목록 |

`write/read(b,extensibility,BodyCodec,ctx)`는 버전별 외부 프레이밍과 트랜잭션을 제공한다. Mutable writer의 본문 콜백은 개별 멤버 순회 및 XCDR1 sentinel을 작성해야 한다. Mutable reader는 `read_mutable` 또는 `read_mutable_with_options`를 사용한다. 일반 read의 APPENDABLE 꼬리 처리는 XCDR2 DHEADER가 있을 때만 적용된다. XCDR1 평문 APPENDABLE에서 임의의 다음 데이터까지 건너뛰지 않는다.

| 멤버 작성 API | 계약 |
|---|---|
| `write_mutable_member(b,id,mu,length,fn,ctx)` | length는 본문 바이트 수이며 실제 값과 일치해야 함. XCDR2 LC4. |
| `write_mutable_member_compact(...)` | 스키마 고정 크기에서 LC0~3 선택 가능, 나머지 LC4. XCDR1 기존 PID 동일. |
| `write_mutable_member_sized(b,id,mu,fn,ctx)` | 본문 한 번만 작성, XCDR1 extended PID / XCDR2 LC4 길이 패치. 64KiB 초과도 payload 이동 없이 처리. |
| `write_mutable_member_reused_length(b,id,mu,lc,fn,ctx)` | XCDR2 LC5~7 전용. 본문 첫 uint32를 NEXTINT로 재사용하며 실제 본문 길이 검증. 스키마가 LC를 선택해야 함. |
| `read_mutable(b,fn,ctx,required,required_count[,profile])` | ID 기반 콜백으로 처리. required 목록의 모든 ID가 실제 HANDLED여야 함. |
| `read_mutable_with_options(b,fn,ctx,required,count,options)` | 독립 헤더/길이 호환 설정. strict 기본 유지. |

`MemberReader`의 결과: HANDLED는 알려진 멤버를 정확히 소비, UNKNOWN은 커서 이동 없음(unknown MU는 실패), ERROR는 실패, HANDLED_APPENDABLE은 XCDR1에서 스키마로 허용한 bounded 꼬리 skip(XCDR2는 정확 소비). 중복 ID는 UNKNOWN도 포함하여 거부한다. `MutableMemberTracker`는 32개까지 인라인 저장하고 초과분은 해시로 추적한다. 이는 평균적인 탐색 비용 최적화이며 공격자 입력의 모든 CPU 비용을 제한한다는 의미는 아니다. XCDR1의 각 멤버는 새 정렬 원점으로 처리된다.

## 4. Union

일반 Union은 discriminator와 branch를 `write_union_body/read_union_body`로 순차 처리한다. 활성 브랜치 선택이 필요하면 `write_selected_union/read_selected_union`과 `BranchSelector`를 쓴다. `union_body/selected_union`은 저수준 함수로 호출자 트랜잭션이 필요하다. 선택 콜백이 nullptr branch를 반환하면 활성 브랜치 없음으로 처리한다.

Mutable Union은 discriminator ID=0, MU=true로 쓰고 선택된 branch는 nonzero ID를 사용한다. `write_mutable_union(b,disc,disc_length,select,branch_length,ctx[,branch_mu])`는 고정 길이, `write_mutable_union_sized(b,disc,disc_length,select,ctx[,branch_mu])`는 가변 브랜치 길이 패치 방식이다. `UnionSelector`는 ctx의 discriminator에 따라 ID/코덱을 선택한다.

`read_mutable_union(b,disc,select,ctx[,options,branch_present[,compat]])`는 헤더를 한 번 순회하여 범위를 저장한 뒤 discriminator, 활성 브랜치를 읽는다. 인라인 8개 이후 해시를 사용한다. 멤버 순서와 무관하지만 중복, 누락 discriminator, 미해석 MU는 거부한다. `allow_missing_selected`는 송신 스키마상 활성 브랜치가 없었음이 확인된 경우만 신뢰 설정으로 사용한다. `selected_tail` 및 `Xcdr1CompatOptions`는 4장의 계약과 동일하다. branch_present는 성공할 때만 갱신된다.

## 5. Optional

- XCDR1 plain/appendable: `write_optional_xcdr1(b,id,present,length,fn,ctx[,mu])` / `read_optional_xcdr1(b,id,present,fn,ctx[,tail[,compat]])`. absent PID length=0, present length>0. XCDR1 멤버 로컬 원점에서 길이를 검증한다.
- XCDR2 plain/delimited: `write_optional(b,present,fn,ctx)` / `read_optional(b,present,fn,ctx)`. 한 바이트 bool presence, present일 때만 본문. XCDR1은 거부한다.
- MUTABLE의 optional은 멤버 생략/존재를 스키마가 판단한다. 위 plain optional API를 mutable 멤버 omission에 그대로 적용하지 않는다.

## 6. 실행 예제 및 시험

[aggregates.cpp](examples/aggregates.cpp)는 XCDR1/2, LE/BE에서 FINAL/APPENDABLE/MUTABLE 구조체, optional present/absent, Mutable Union, 두 Map profile, 잘린 입력의 staging 보존을 검증한다. 실제 제품의 IDL 파서/벤더 코드 생성과는 별개다. 빌드: 7장의 일괄 실행 명령 참조.

소스: [AggregateCodec.h](../../include/dds/cdr/AggregateCodec.h), [AggregateCodec.cpp](../../src/AggregateCodec.cpp), [MutableUnionReader.cpp](../../src/MutableUnionReader.cpp), [CollectionCodec.cpp](../../src/CollectionCodec.cpp), [MutableMemberTracker.h](../../include/dds/cdr/detail/MutableMemberTracker.h). 대표 검증: `test_aggregate`, `test_collection`, `test_map_profile`, `test_mutable_union`, `test_review_evolution`, `test_allocation_rollback`, `test_composite_budget`, `test_sized_member`, `test_reused_length`.
