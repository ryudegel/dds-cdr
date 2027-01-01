// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
#include "Xcdr1Codec.h"
namespace dds::cdr {
/// @brief 스키마 확장성 분류. 프레이밍 및 멤버 순회 방식을 결정한다.
enum class Extensibility { FINAL, APPENDABLE, MUTABLE };
/// @brief 본문 코덱 콜백. ctx의 타입, 수명, 읽기/쓰기 방향은 호출자가 관리한다.
using BodyCodec=bool (*)(CdrBuffer&,void*);
// HANDLED_APPENDABLE opts into skipping a bounded XCDR1 APPENDABLE tail.
// XCDR2 accepts it only when the member was consumed exactly.
/// @brief 알려진 멤버, 미지원 멤버, 오류, 스키마 기반 APPENDABLE 꼬리 처리 결과.
enum class MemberResult { HANDLED, UNKNOWN, ERROR, HANDLED_APPENDABLE };
/// @brief XCDR1의 알려진 멤버 경계에서 허용할 꼬리 정책. 기본 EXACT.
enum class Xcdr1MemberTail { EXACT, APPENDABLE };
// Opt-in only; never negotiate from untrusted sample bytes. Legacy padding
// applies solely to known, fully decoded XCDR1 mutable structure members.
/// @brief 기존 단일 호환 프로파일. 신뢰된 피어 설정에서만 선택한다.
enum class Xcdr1MutableProfile { STRICT, OPENDDS_LEGACY_USER_TYPE, PADDED_LENGTH };

// Receive only, selected from trusted peer/schema configuration. The two
// legacy deviations are independent. Padded lengths accept only the exact
// 1..3 zero bytes needed to align a fully decoded known member to 4 bytes.
// APPENDABLE tail skipping is a separate schema-aware policy. Unknown MU
// members, malformed headers and nonzero legacy padding remain rejected.
// Strict defaults and every existing writer are unchanged.
/// @brief 수신 전용 XCDR1 헤더/길이 호환 옵션. 독립적이며 기본은 엄격하다.
struct Xcdr1CompatOptions {
    Xcdr1ParameterProfile header=Xcdr1ParameterProfile::STRICT;
    bool allow_padded_length=false;
};

/// @brief Mutable Union 선택 브랜치의 꼬리 및 생략 허용 정책.
struct MutableUnionReadOptions {
    Xcdr1MemberTail selected_tail=Xcdr1MemberTail::EXACT;
    // Only when the writer schema confirms the discriminator had no active branch.
    bool allow_missing_selected=false;
};
/// @brief ID 기반 본문 선택. UNKNOWN은 커서를 이동시키지 않아야 한다.
using MemberReader=MemberResult (*)(CdrBuffer&,uint32_t,void*);
/// @brief discriminator 처리 후 브랜치 콜백 반환. nullptr은 활성 브랜치 없음.
using BranchSelector=bool (*)(CdrBuffer&,void*,BodyCodec&);
/// @brief 구조체/Union/Optional 프레이밍 및 스트림 트랜잭션.
/// @warning 외부 ctx 변경은 Rollback 대상이 아니다. 복합 읽기는 독립 staging을 사용한다.
class AggregateCodec {
public:
    // Mutable bodies own member iteration, unknown-member policy and XCDR1 sentinel.
    /// @brief 확장성에 맞춰 fn(b,ctx)를 호출하고 전체 쓰기를 commit한다.
    static bool write(CdrBuffer&,Extensibility,BodyCodec,void*);
    /// @brief 제한된 본문을 읽는다. APPENDABLE은 허용된 미사용 꼬리를 건너뛴다.
    static bool read(CdrBuffer&,Extensibility,BodyCodec,void*);
    // Direction-specific transactional union bodies; callbacks publish external state separately.
    /// @brief discriminator와 branch 순차 쓰기. 실패 시 스트림 복원.
    static bool write_union_body(CdrBuffer&,BodyCodec,BodyCodec,void*);
    /// @brief discriminator와 branch 순차 읽기. 실패 시 스트림 복원.
    static bool read_union_body(CdrBuffer&,BodyCodec,BodyCodec,void*);
    /// @brief discriminator 처리 및 선택 브랜치 쓰기를 하나의 트랜잭션으로 묶는다.
    static bool write_selected_union(CdrBuffer&,BranchSelector,void*);
    /// @brief discriminator 처리 및 선택 브랜치 읽기를 하나의 트랜잭션으로 묶는다.
    static bool read_selected_union(CdrBuffer&,BranchSelector,void*);
    // Legacy raw helpers require a caller-owned transaction.
    // Discriminator callback selects the active branch in context.
    /// @brief 두 콜백 순차 실행. 호출자가 트랜잭션을 제공해야 한다.
    static bool union_body(CdrBuffer&,BodyCodec discriminator,BodyCodec branch,void*);
    // XCDR2 plain/delimited optional presence, not mutable member omission.
    /// @brief ID/MU와 정확한 payload length(바이트)를 가진 멤버 쓰기. XCDR2 LC4 기본.
    static bool write_mutable_member(CdrBuffer&,uint32_t id,bool mu,uint32_t length,BodyCodec,void*);
    // Explicit opt-in for schema-known fixed-size members; same length contract.
    // XCDR2 uses LC0..3 when possible; XCDR1 is unchanged.
    /// @brief 고정 크기 멤버의 compact LC 사용. 실제 본문은 length와 일치해야 한다.
    static bool write_mutable_member_compact(CdrBuffer&,uint32_t id,bool mu,uint32_t length,BodyCodec,void*);
    // Single-pass variable body: XCDR1 extended PID, XCDR2 LC4.
    // Body is called once; patch actual length after successful encoding.
    // XCDR1 always uses the extended header, even for small members.
    // Size parity: CdrSizeCalculator::sized_member_header(id), then body
    // with a member-local ScopedOrigin for XCDR1.
    /// @brief 실제 본문을 한 번 쓰고 길이를 패치한다. 실패/예외 시 스트림 복원.
    static bool write_mutable_member_sized(CdrBuffer&,uint32_t id,bool mu,BodyCodec,void*);
    // XCDR2 only: schema-selected LC5/6/7, reusing the body's first
    // uint32 as NEXTINT. Verify exact encoded length before commit.
    /// @brief XCDR2 LC5~7 전용. 첫 uint32와 뒤 payload 길이가 일치해야 한다.
    static bool write_mutable_member_reused_length(CdrBuffer&,uint32_t id,bool mu,uint8_t lc,BodyCodec,void*);
    // Discriminator id is zero. Selector supplies the active branch id and codec.
    /// @brief ctx의 discriminator에서 활성 ID/코덱 선택. 활성 ID=0 금지, nullptr은 미선택.
    using UnionSelector=bool (*)(void*,uint32_t&,BodyCodec&);
    /// @brief 고정 길이 Mutable Union. 브랜치 MU=false인 호환 overload.
    static bool write_mutable_union(CdrBuffer&,BodyCodec discriminator,uint32_t discriminator_length,UnionSelector,uint32_t branch_length,void*);
    // Explicit branch MU from the selected writer-side schema; legacy overload uses false.
    /// @brief discriminator_length/branch_length는 실제 본문 바이트 길이, MU는 스키마 값.
    static bool write_mutable_union(CdrBuffer&,BodyCodec discriminator,uint32_t discriminator_length,UnionSelector,uint32_t branch_length,void*,bool branch_must_understand);
    // Single-pass variable selected branch; fixed discriminator length is
    // schema-known. XCDR2 discriminator uses compact header, branch uses sized
    // LC4 (XCDR1 extended PID). Existing union overloads are unchanged.
    /// @brief 고정 discriminator와 가변 길이 브랜치 패치 방식의 Mutable Union 쓰기.
    static bool write_mutable_union_sized(CdrBuffer&,BodyCodec discriminator,uint32_t discriminator_length,UnionSelector,void*,bool branch_must_understand=false);
    /// @brief 엄격 기본 정책의 Mutable Union 읽기. 브랜치 존재 여부는 반환하지 않는다.
    static bool read_mutable_union(CdrBuffer&,BodyCodec discriminator,UnionSelector,void*);
    // On success, reports whether the selected reader branch was on the wire.
    /// @brief 선택 브랜치가 실제 존재했는지 성공 시 branch_present에 반영한다.
    static bool read_mutable_union(CdrBuffer&,BodyCodec discriminator,UnionSelector,void*,
                                   MutableUnionReadOptions,bool& branch_present);
    /// @brief 브랜치 및 XCDR1 호환 옵션 명시. 실패 시 branch_present 불변.
    static bool read_mutable_union(CdrBuffer&,BodyCodec discriminator,UnionSelector,void*,
                                   MutableUnionReadOptions,bool& branch_present,Xcdr1CompatOptions);
    /// @brief 엄격 Mutable 읽기. required 배열의 count개 ID 모두 처리되어야 한다.
    static bool read_mutable(CdrBuffer&,MemberReader,void*,const uint32_t* required=nullptr,size_t required_count=0);
    /// @brief 이전 단일 XCDR1 프로파일을 명시하는 overload.
    static bool read_mutable(CdrBuffer&,MemberReader,void*,const uint32_t*,size_t,Xcdr1MutableProfile);
    // Named entry avoids ambiguity with legacy enum overload and {} calls.
    /// @brief 헤더/길이 옵션 독립 선택. 중복 및 unknown MU 거부.
    static bool read_mutable_with_options(CdrBuffer&,MemberReader,void*,const uint32_t*,size_t,Xcdr1CompatOptions);
    /// @brief 선택 콜백과 활성 본문 실행. 호출자 트랜잭션 전제.
    static bool selected_union(CdrBuffer&,BranchSelector,void*);
    /// @brief XCDR1 Optional PID 및 정확한 경계 확인. 성공 시 present 갱신.
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*);
    /// @brief XCDR1 Optional에 스키마 기반 꼬리 정책 명시.
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*,Xcdr1MemberTail);
    /// @brief 꼬리/호환 설정 명시. ctx는 별도 staging 책임.
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*,Xcdr1MemberTail,Xcdr1CompatOptions);
    /// @brief XCDR1 Optional. absent 길이 0, present 양수 length, MU 기본 false.
    static bool write_optional_xcdr1(CdrBuffer&,uint32_t id,bool present,uint32_t length,BodyCodec,void*);
    /// @brief XCDR1 Optional MU 명시. present일 때 실제 본문 길이 검증.
    static bool write_optional_xcdr1(CdrBuffer&,uint32_t id,bool present,uint32_t length,BodyCodec,void*,bool must_understand);
    /// @brief XCDR2 plain/delimited Optional presence 기록. present일 때만 fn 실행.
    static bool write_optional(CdrBuffer&,bool present,BodyCodec,void*);
    /// @brief XCDR2 Optional. 성공 시 present 갱신. 외부 ctx는 호출자 책임.
    static bool read_optional(CdrBuffer&,bool& present,BodyCodec,void*);
private:
    /// @brief 고정 길이 멤버의 공통 쓰기. compact 선택 및 정확한 길이 검증.
    static bool write_mutable_member_impl(CdrBuffer&,uint32_t,bool,uint32_t,BodyCodec,void*,bool compact);
};
}
