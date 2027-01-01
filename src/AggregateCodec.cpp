// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/detail/MutableMemberTracker.h"
#include "dds/cdr/detail/Xcdr1Compat.h"
#include <optional>
#include <limits>
namespace dds::cdr {
namespace {
/// @brief 지원 확장성 열거값만 허용한다.
bool valid_extensibility(Extensibility e) noexcept {
    return e==Extensibility::FINAL||e==Extensibility::APPENDABLE||e==Extensibility::MUTABLE;
}
}
/// @brief 버전과 확장성에 맞는 프레이밍 및 본문 전체 쓰기.
bool AggregateCodec::write(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    // 콜백 실패/예외 시 헤더까지 Rollback.
    CdrBuffer::WriteTransaction tx(b);
    if(!fn||!tx.valid()||!valid_extensibility(e))return false;
    // XCDR1 및 FINAL은 외부 DHEADER 없음. Mutable 순회/sentinel은 본문 책임.
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return tx.commit(fn(b,ctx));
    // XCDR2 APPENDABLE/MUTABLE은 DHEADER 예약 및 길이 패치.
    size_t marker=0;
    return tx.commit(Xcdr2Codec::begin_delimited(b,marker)&&fn(b,ctx)&&Xcdr2Codec::end_delimited(b,marker));
}
/// @brief 확장성에 맞게 읽기 경계를 구성한다. ctx 원자화는 호출자 책임.
bool AggregateCodec::read(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    // 커서/예산 snapshot 및 깊이 제한.
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    return tx.commit([&]()->bool{
    if(!fn||!valid_extensibility(e))return false;
    // DHEADER가 없는 형식은 스키마 기반 본문 처리에 맡긴다.
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return fn(b,ctx);
    size_t end=0;
    if(!Xcdr2Codec::read_delimited_body(b,end))return false;
    // 가드로 본문 끝을 고정해 다음 샘플/멤버 침범 방지.
    CdrBuffer::ScopedReadLimit guard(b,end);
    if(!guard.valid()||!fn(b,ctx))return false;
    // APPENDABLE은 꼬리 skip, MUTABLE은 정확한 소진 요구.
    return e==Extensibility::APPENDABLE?b.seek(end):b.position()==end;
    }());
}
/// @brief 두 Union 콜백 직접 순차 실행. 외부 트랜잭션 전제.
bool AggregateCodec::union_body(CdrBuffer& b,BodyCodec discriminator,BodyCodec branch,void* ctx){
    return discriminator&&branch&&discriminator(b,ctx)&&branch(b,ctx);
}
/// @brief 두 Union 본문을 쓰기 트랜잭션으로 묶는다.
bool AggregateCodec::write_union_body(CdrBuffer& b,BodyCodec disc,BodyCodec branch,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    return tx.valid()&&tx.commit(union_body(b,disc,branch,ctx));
}
/// @brief 두 Union 본문을 읽기 트랜잭션으로 묶는다.
bool AggregateCodec::read_union_body(CdrBuffer& b,BodyCodec disc,BodyCodec branch,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    return b.depth_valid()&&tx.commit(union_body(b,disc,branch,ctx));
}
/// @brief discriminator와 선택 브랜치 전체 쓰기.
bool AggregateCodec::write_selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    return tx.valid()&&tx.commit(selected_union(b,select,ctx));
}
/// @brief discriminator와 선택 브랜치 전체 읽기.
bool AggregateCodec::read_selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    return b.depth_valid()&&tx.commit(selected_union(b,select,ctx));
}
/// @brief XCDR2 Optional presence 쓰기. present일 때만 본문 호출.
bool AggregateCodec::write_optional(CdrBuffer& b,bool present,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    // absent는 fn 없어도 된다. XCDR1은 이 API에서 거부.
    return b.version()==CdrVersion::XCDR2&&(!present||fn)&&ValueCodec::write_bool(b,present)&&(!present||fn(b,ctx));
    }());
}
/// @brief XCDR2 Optional 읽기. 성공 시에만 present 갱신.
bool AggregateCodec::read_optional(CdrBuffer& b,bool& present,BodyCodec fn,void* ctx){
    // 출력 플래그와 입력 alias 방지.
    if(b.aliases(&present,sizeof(present)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    // 임시 플래그로 본문 실패 시 기존 present 보존.
    bool p=false;
    if(b.version()!=CdrVersion::XCDR2||!ValueCodec::read_bool(b,p)||(p&&(!fn||!fn(b,ctx)))||!tx.commit(true))return false;
    present=p;return true;
}
/// @brief 엄격 기본 정책의 Mutable reader.
bool AggregateCodec::read_mutable(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count){
    return read_mutable(b,fn,ctx,required,required_count,Xcdr1MutableProfile::STRICT);
}
/// @brief 레거시 단일 프로파일을 독립 옵션으로 변환.
bool AggregateCodec::read_mutable(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count,Xcdr1MutableProfile profile){
    Xcdr1CompatOptions options;
    // 헤더 차이/패딩 차이는 각각 명시적 선택으로만 적용.
    switch(profile){
    case Xcdr1MutableProfile::STRICT:break;
    case Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE:options.header=Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE;break;
    case Xcdr1MutableProfile::PADDED_LENGTH:options.allow_padded_length=true;break;
    default:return false;
    }
    return read_mutable_with_options(b,fn,ctx,required,required_count,options);
}
/// @brief Mutable 구조체 헤더, 중복 ID, 필수 멤버, MU 검사.
bool AggregateCodec::read_mutable_with_options(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count,Xcdr1CompatOptions options){
    // 콜백, required 배열, 버전에 맞는 옵션을 검사한다.
    if(!fn||(!required&&required_count)||!detail::valid_compat(b.version(),options))return false;
    // 스키마 설정을 지역 본문 상태로 전달한다.
    struct State {MemberReader fn;void* ctx;const uint32_t* required;size_t count;Xcdr1CompatOptions options;};
    auto body=[](CdrBuffer& buf,void* opaque)->bool{
        auto& state=*static_cast<State*>(opaque);
        const bool v2=buf.version()==CdrVersion::XCDR2;
        // 현재 구조체만의 ID/처리 상태. 중첩 구조체와 공유하지 않는다.
        detail::MutableMemberTracker members;
        auto complete=[&](){return members.complete(state.required,state.count);};
        // XCDR1 sentinel, XCDR2 DHEADER 소진으로 순회 종료.
        while(!v2||buf.remaining()){
            uint32_t id=0;bool mu=false;size_t end=0;
            // 헤더가 검증한 절대 끝 주소를 읽기 제한으로 사용.
            if(v2){MemberHeader h;if(!Xcdr2Codec::read_member_header(buf,h))return false;id=h.id;mu=h.must_understand;end=h.end;}
            else{ParameterHeader h;if(!Xcdr1Codec::read_parameter_header(buf,h,state.options.header))return false;if(h.sentinel)return complete();id=h.id;mu=h.must_understand;end=h.end;}
            // UNKNOWN도 작업량을 소비하고 중복 ID로 추적한다.
            if(!buf.consume_elements(1))return false;
            auto* handled=members.insert(id);
            if(!handled)return false;
            // 콜백이 현재 멤버 payload 경계를 넘어 접근하지 못하게 한다.
            CdrBuffer::ScopedReadLimit guard(buf,end);
            // XCDR1은 멤버 본문마다 로컬 정렬 원점 적용.
            std::optional<CdrBuffer::ScopedOrigin> origin;
            if(!v2)origin.emplace(buf);
            if(!guard.valid())return false;
            // UNKNOWN이면 시작 위치 보존을 확인한다.
            const size_t start=buf.position();
            const auto result=state.fn(buf,id,state.ctx);
            if(result==MemberResult::ERROR)return false;
            // 미해석 MU 및 일부를 소비한 UNKNOWN은 허용하지 않는다.
            if(result==MemberResult::UNKNOWN){if(mu||buf.position()!=start)return false;}
            else {
                if(result!=MemberResult::HANDLED&&result!=MemberResult::HANDLED_APPENDABLE)return false;
                // 스키마 인지 콜백이 허용된 APPENDABLE 꼬리 정책을 선택.
                const auto tail=result==MemberResult::HANDLED_APPENDABLE?Xcdr1MemberTail::APPENDABLE:Xcdr1MemberTail::EXACT;
                // 길이/패딩 검증 완료 후에만 처리 상태 기록.
                if(!detail::finish_known_member(buf,start,end,tail,state.options))return false;
                *handled=true;
            }
            // 허용된 꼬리 또는 미해석 멤버를 복사 없이 건너뛴다.
            if(!buf.seek(end))return false;
        }
        // 필수 ID가 모두 존재하고 처리됐는지 검사.
        return complete();
    };
    State state{fn,ctx,required,required_count,options};
    // 상위 read가 프레이밍과 전체 Rollback을 제공한다.
    return read(b,Extensibility::MUTABLE,body,&state);
}
/// @brief discriminator와 선택 본문을 직접 실행하는 저수준 함수.
bool AggregateCodec::selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    // nullptr 브랜치는 스키마상 활성 브랜치 없음.
    BodyCodec branch=nullptr;
    return select&&select(b,ctx,branch)&&(!branch||branch(b,ctx));
}
/// @brief 엄격한 꼬리 정책의 XCDR1 Optional 읽기 overload.
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx){
    return read_optional_xcdr1(b,id,present,fn,ctx,Xcdr1MemberTail::EXACT);
}
/// @brief 꼬리 정책 명시, 기본 호환 옵션 사용.
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx,Xcdr1MemberTail tail){
    return read_optional_xcdr1(b,id,present,fn,ctx,tail,{});
}
/// @brief 지정 PID의 XCDR1 Optional 읽기. 실패 시 present/스트림 보존.
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx,Xcdr1MemberTail tail,Xcdr1CompatOptions options){
    // 버전, 호환/꼬리 정책, 출력 alias 검사.
    if(b.version()!=CdrVersion::XCDR1||!detail::valid_compat(b.version(),options)||
       !detail::valid_tail(tail)||b.aliases(&present,sizeof(present)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    bool p=false;
    const bool ok=[&]()->bool{
        ParameterHeader h;
        // sentinel 또는 다른 ID는 이 Optional이 아니다.
        if(!Xcdr1Codec::read_parameter_header(b,h,options.header)||h.sentinel||h.id!=id)return false;
        const size_t start=b.position();
        // 길이 0은 absent. 본문 콜백 미호출.
        if(h.end==start)return true;
        // 멤버 로컬 정렬 원점 및 읽기 한도 설정.
        CdrBuffer::ScopedReadLimit guard(b,h.end);
        CdrBuffer::ScopedOrigin origin(b);
        if(!guard.valid()||!fn||!fn(b,ctx))return false;
        // 스키마/호환 정책에 맞는 정확한 끝 또는 허용된 꼬리만 인정.
        if(!detail::finish_known_member(b,start,h.end,tail,options))return false;
        p=true;return true;
    }();
    // 지역 가드 소멸 후 commit하고 present 공개.
    if(!tx.commit(ok))return false;
    present=p;return true;
}
/// @brief MU=false 기본 XCDR1 Optional 쓰기 overload.
bool AggregateCodec::write_optional_xcdr1(CdrBuffer& b,uint32_t id,bool present,uint32_t length,BodyCodec fn,void* ctx){
    return write_optional_xcdr1(b,id,present,length,fn,ctx,false);
}
/// @brief XCDR1 Optional PID, presence, 본문 길이, MU 명시.
bool AggregateCodec::write_optional_xcdr1(CdrBuffer& b,uint32_t id,bool present,uint32_t length,BodyCodec fn,void* ctx,bool mu){
    // 길이 0은 absent 전용. present는 양수 길이와 콜백 필요.
    if(b.version()!=CdrVersion::XCDR1||(present&&(!fn||!length)))return false;
    CdrBuffer::WriteTransaction tx(b);
    // absent는 입력 length와 무관하게 길이 0을 기록한다.
    if(!tx.valid()||!Xcdr1Codec::write_parameter_header(b,id,mu,present?length:0))return false;
    const size_t start=b.position();
    // 멤버 로컬 원점의 실제 본문 길이 확인.
    const bool ok=[&]{CdrBuffer::ScopedOrigin origin(b);return !present||(fn(b,ctx)&&b.position()-start==length);}();
    return tx.commit(ok);
}
/// @brief 고정 길이 멤버 쓰기. XCDR2 LC4 사용.
bool AggregateCodec::write_mutable_member(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx){
    return write_mutable_member_impl(b,id,mu,length,fn,ctx,false);
}
/// @brief 스키마 고정 크기의 compact header 사용.
bool AggregateCodec::write_mutable_member_compact(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx){
    return write_mutable_member_impl(b,id,mu,length,fn,ctx,true);
}
/// @brief 고정 길이 쓰기 공통 구현. 실제 length 바이트를 요구한다.
bool AggregateCodec::write_mutable_member_impl(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx,bool compact){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!fn)return false;
    const bool v1=b.version()==CdrVersion::XCDR1;
    // XCDR1 PID 또는 XCDR2 LC 헤더를 선택한다.
    if(v1?!Xcdr1Codec::write_parameter_header(b,id,mu,length):!Xcdr2Codec::write_member_header(b,id,mu,compact?Xcdr2Codec::compact_length_code(length):uint8_t(4),length))return false;
    const size_t start=b.position();
    const bool ok=[&]{
        // XCDR1만 독립 원점 적용, XCDR2는 기존 원점 유지.
        std::optional<CdrBuffer::ScopedOrigin> origin;
        if(v1)origin.emplace(b);
        // 명시한 길이와 실제 증가량이 일치해야 commit.
        return fn(b,ctx)&&b.position()-start==length;
    }();
    return tx.commit(ok);
}
/// @brief 가변 멤버 본문을 한 번 작성하고 실제 길이 패치.
bool AggregateCodec::write_mutable_member_sized(CdrBuffer& b,uint32_t id,bool mu,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    // 지원 ID 범위/콜백/append 상태 검사.
    if(!tx.valid()||!fn||id>=0x0fffffffu)return false;
    const bool v1=b.version()==CdrVersion::XCDR1;
    // Reserve the final header form from the outset. No insertion or
    // relocation of serialized payload, even when the length exceeds 64 KiB.
    if(v1){
        // endian에 맞춰 PID_EXTENDED와 slength=8을 uint32로 조립.
        const uint32_t extended=b.endianness()==Endianness::LITTLE?0x00087f01u:0x7f010008u;
        // 장형 헤더 MU 비트, ID 및 길이 placeholder 기록.
        const uint32_t member=id|(mu?0x40000000u:0u);
        const uint32_t zero=0;
        if(!b.write_scalar(&extended,4)||!b.write_scalar(&member,4)||!b.write_scalar(&zero,4))return false;
    // XCDR2 LC4는 별도 NEXTINT 길이 placeholder.
    }else if(!Xcdr2Codec::write_member_header(b,id,mu,4,0))return false;
    const size_t start=b.position();
    const bool ok=[&]{
        // XCDR1 멤버 로컬 원점 적용 후 복원.
        std::optional<CdrBuffer::ScopedOrigin> origin;
        if(v1)origin.emplace(b);
        return fn(b,ctx);
    }();
    // 실패/역방향 이동/uint32 길이 범위 초과 확인.
    if(!ok||b.position()<start)return false;
    const size_t length=b.position()-start;
    if(length>std::numeric_limits<uint32_t>::max())return false;
    // 본문 직전 예약 길이 필드에 실제 증가량 패치.
    return tx.commit(b.patch_u32(start-4,static_cast<uint32_t>(length)));
}
/// @brief LC5~7의 본문 첫 uint32를 NEXTINT로 재사용한다.
bool AggregateCodec::write_mutable_member_reused_length(CdrBuffer& b,uint32_t id,bool mu,uint8_t lc,BodyCodec fn,void* ctx){
    // XCDR2 및 지원 LC, 콜백 검사. 스키마가 올바른 LC 선택 책임.
    if(b.version()!=CdrVersion::XCDR2||lc<5||lc>7||!fn)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!Xcdr2Codec::write_member_header(b,id,mu,lc))return false;
    const size_t start=b.position();
    // 본문이 count 자체를 포함하고 있는지 검사.
    if(!fn(b,ctx)||b.position()<start||b.position()-start<4)return false;
    // 콜백에 의한 재할당 종료 후 주소 취득.
    const auto* p=b.bytes().data()+start;
    uint32_t count=0;
    // 비정렬 uint32 직접 접근 대신 와이어 바이트에서 값 복원.
    for(unsigned i=0;i<4;++i){
        const unsigned shift=8u*(b.endianness()==Endianness::LITTLE?i:3u-i);
        count|=static_cast<uint32_t>(p[i])<<shift;
    }
    // LC5/6/7은 각각 1/4/8바이트 단위 count 해석.
    const size_t width=lc==5?1u:lc==6?4u:8u;
    const size_t payload=b.position()-start-4;
    // Division first: avoid multiplication overflow on 32-bit targets.
    // 나머지 및 몫 비교로 overflow 없는 길이 검증.
    return tx.commit(payload%width==0&&payload/width==count);
}
/// @brief 브랜치 MU=false의 호환 overload.
bool AggregateCodec::write_mutable_union(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,uint32_t bl,void* ctx){
    return write_mutable_union(b,disc,dl,select,bl,ctx,false);
}
/// @brief 고정 discriminator 및 선택 브랜치 길이의 Mutable Union 쓰기.
bool AggregateCodec::write_mutable_union(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,uint32_t bl,void* ctx,bool mu){
    if(!disc||!select)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    size_t marker=0;
    const bool v2=b.version()==CdrVersion::XCDR2;
    // XCDR2 외부 DHEADER 예약, XCDR1은 끝에서 sentinel.
    if(v2&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    // discriminator ID=0, MU=true로 먼저 기록.
    if(!write_mutable_member(b,0,true,dl,disc,ctx))return false;
    uint32_t id=0;BodyCodec branch=nullptr;
    // 활성 브랜치는 nonzero ID와 코덱, 미선택은 생략.
    if(!select(ctx,id,branch)||(branch&&(!id||!write_mutable_member(b,id,mu,bl,branch,ctx))))return false;
    return tx.commit(v2?Xcdr2Codec::end_delimited(b,marker):Xcdr1Codec::write_sentinel(b));
}
/// @brief 고정 discriminator와 가변 브랜치의 단일 패스 Mutable Union 쓰기.
bool AggregateCodec::write_mutable_union_sized(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,void* ctx,bool mu){
    if(!disc||!select)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    size_t marker=0;
    const bool v2=b.version()==CdrVersion::XCDR2;
    if(v2&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    // discriminator의 고정 길이에 compact header 사용.
    if(!write_mutable_member_compact(b,0,true,dl,disc,ctx))return false;
    uint32_t id=0;BodyCodec branch=nullptr;
    // 브랜치는 실제 본문을 한 번 쓰고 길이를 패치한다.
    if(!select(ctx,id,branch)||(branch&&(!id||!write_mutable_member_sized(b,id,mu,branch,ctx))))return false;
    // 버전별 종료까지 성공해야 Union 전체 commit.
    return tx.commit(v2?Xcdr2Codec::end_delimited(b,marker):Xcdr1Codec::write_sentinel(b));
}

}
