// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/detail/Xcdr1Compat.h"
#include <array>
#include <optional>
#include <unordered_map>

namespace dds::cdr {
namespace {
/// @brief ID/MU 및 검증된 절대 payload 범위(시작 포함, 끝 제외).
struct MemberRange {
    uint32_t id;
    bool must_understand;
    size_t start,end;
};

// Typical unions have only two members. Keep the common case inline;
// allocate a hash table only when the inline capacity is exceeded.
/// @brief 순서와 무관한 discriminator/브랜치 탐색용 지역 인덱스.
class MemberIndex {
    // 8개까지 동적 할당 없이 저장한다.
    static constexpr size_t inline_capacity=8;
    std::array<MemberRange,inline_capacity> local_{};
    size_t used_=0;
    std::optional<std::unordered_map<uint32_t,MemberRange>> extra_;
public:
    /// @brief 인라인 및 overflow 해시의 ID 조회. 없으면 nullptr.
    const MemberRange* find(uint32_t id) const {
        // 등록된 슬롯만 조회한다.
        for(size_t i=0;i<used_;++i)if(local_[i].id==id)return &local_[i];
        if(extra_){
            const auto it=extra_->find(id);
            if(it!=extra_->end())return &it->second;
        }
        return nullptr;
    }
    /// @brief 중복 ID 거부 및 멤버 범위 추가. 할당 예외는 상위 전파.
    bool insert(MemberRange member){
        if(find(member.id))return false;
        // 8개까지 배열, 이후에는 해시의 평균 상수 시간 조회.
        if(used_<inline_capacity)local_[used_++]=member;
        else {
            if(!extra_)extra_.emplace();
            extra_->emplace(member.id,member);
        }
        return true;
    }
};

/// @brief 지정된 멤버 범위만 읽는다. codec은 유효한 콜백이어야 한다.
bool decode_member(CdrBuffer& b,const MemberRange& member,BodyCodec codec,void* ctx,Xcdr1MemberTail tail,Xcdr1CompatOptions options){
    // 헤더 순회 후 원하는 멤버로 이동하고 끝 경계 제한.
    if(!b.seek(member.start))return false;
    CdrBuffer::ScopedReadLimit limit(b,member.end);
    if(!limit.valid())return false;
    // XCDR1 멤버 로컬 원점 설정 및 RAII 복원.
    std::optional<CdrBuffer::ScopedOrigin> origin;
    if(b.version()==CdrVersion::XCDR1)origin.emplace(b);
    // 실제 읽은 길이는 꼬리/호환 정책과 일치해야 한다.
    return codec(b,ctx)&&detail::finish_known_member(b,member.start,member.end,tail,options);
}
/// @brief indexed reader의 콜백, 외부 문맥, 옵션, 지역 결과.
struct UnionReadState {
    BodyCodec discriminator;
    AggregateCodec::UnionSelector select;
    void* context;
    MutableUnionReadOptions options;
    Xcdr1CompatOptions compat;
    bool branch_present=false;
};
/// @brief 모든 멤버 헤더를 순회하고 discriminator와 활성 브랜치만 읽는다.
bool read_union_body_indexed(CdrBuffer& b,void* opaque){
    auto& state=*static_cast<UnionReadState*>(opaque);
    const bool v2=b.version()==CdrVersion::XCDR2;
    // 현재 Union 전용 인덱스. 본문 복사 없이 범위만 기억한다.
    MemberIndex members;
    // discriminator 외 MU는 활성 브랜치 하나만 이해할 수 있다.
    size_t required_branch_members=0;
    // Scan all headers exactly once. Member data is skipped, not copied.
    // XCDR1 sentinel 또는 XCDR2 DHEADER 끝까지 순회.
    while(!v2||b.remaining()){
        MemberRange member{};
        if(v2){
            MemberHeader h;
            if(!Xcdr2Codec::read_member_header(b,h))return false;
            member={h.id,h.must_understand,b.position(),h.end};
        }else{
            ParameterHeader h;
            if(!Xcdr1Codec::read_parameter_header(b,h,state.compat.header))return false;
            if(h.sentinel)break;
            member={h.id,h.must_understand,b.position(),h.end};
        }
        // UNKNOWN도 작업량 차감 및 중복 검사 후 끝으로 이동.
        if(!b.consume_elements(1)||!members.insert(member)||!b.seek(member.end))return false;
        // discriminator 외 MU 둘 이상이면 해석 불가.
        if(member.id!=0&&member.must_understand&&++required_branch_members>1)return false;
    }
    // 멤버를 역순 읽어도 최종 위치는 원래 프레이밍 끝으로 복원.
    const size_t finish=b.position();
    // 필수 discriminator ID=0은 EXACT 정책.
    const auto* disc=members.find(0);
    if(!disc||!decode_member(b,*disc,state.discriminator,state.context,Xcdr1MemberTail::EXACT,state.compat))return false;
    uint32_t id=0;
    BodyCodec branch=nullptr;
    // 활성 브랜치 ID=0 금지. 미선택이면 조회하지 않는다.
    if(!state.select(state.context,id,branch)||(branch&&id==0))return false;
    const auto* selected=branch?members.find(id):nullptr;
    // 선택 브랜치 부재는 신뢰된 스키마 옵션에서만 허용.
    if(branch&&!selected&&!state.options.allow_missing_selected)return false;
    // The discriminator and the selected branch are the only understood members.
    // 미해석 MU가 하나라도 남으면 실패.
    if(required_branch_members!=(selected&&selected->must_understand?size_t(1):size_t(0)))return false;
    // 선택 브랜치만 읽는다. 외부 문맥 원자화는 호출자 책임.
    if(selected&&!decode_member(b,*selected,branch,state.context,state.options.selected_tail,state.compat))return false;
    if(!b.seek(finish))return false;
    // 모든 검사 완료 후 지역 branch_present 설정.
    state.branch_present=selected!=nullptr;
    return true;
}
}
/// @brief 기본 strict 정책 Mutable Union 읽기.
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx){
    bool branch_present=false;
    return read_mutable_union(b,discriminator,select,ctx,{},branch_present);
}
/// @brief 브랜치 옵션 명시, strict XCDR1 호환 설정.
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx,
                                         MutableUnionReadOptions options,bool& branch_present){
    return read_mutable_union(b,discriminator,select,ctx,options,branch_present,{});
}
/// @brief 모든 옵션 명시. 성공 시 branch_present 반영.
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx,
                                         MutableUnionReadOptions options,bool& branch_present,Xcdr1CompatOptions compat){
    // 콜백 및 호환/꼬리 설정과 출력 alias 검사.
    if(!discriminator||!select||!detail::valid_compat(b.version(),compat)||
       !detail::valid_tail(options.selected_tail)||b.aliases(&branch_present,sizeof(branch_present)))return false;
    UnionReadState state{discriminator,select,ctx,options,compat,false};
    // Aggregate::read provides the transaction and the XCDR2 DHEADER boundary.
    // 외부 read commit 후에만 존재 여부 공개.
    if(!read(b,Extensibility::MUTABLE,read_union_body_indexed,&state))return false;
    branch_present=state.branch_present;
    return true;
}
}
