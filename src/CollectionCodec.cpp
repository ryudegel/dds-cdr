// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <limits>
namespace dds::cdr {
namespace {
/// @brief 지원되는 Collection 종류만 허용한다.
bool valid_kind(CollectionKind k){
    return k==CollectionKind::ARRAY||k==CollectionKind::SEQUENCE||k==CollectionKind::MAP;
}
/// @brief 지원 Map 프로파일 확인.
bool valid_profile(Xcdr2MapProfile p){
    return p==Xcdr2MapProfile::XTYPES_1_3_PRINTED||p==Xcdr2MapProfile::COUNTED;
}
}
/// @brief 기존 printed 1.3 Map 정책 보존.
bool CollectionCodec::write(CdrBuffer& b,CollectionKind k,bool primitive,size_t n,size_t bound,ElementCodec fn,void* ctx){
    return write(b,k,primitive,n,bound,fn,ctx,Xcdr2MapProfile::XTYPES_1_3_PRINTED);
}
/// @brief 스키마 분류, 개수, 상한, 콜백으로 Collection 전체 쓰기.
bool CollectionCodec::write(CdrBuffer& b,CollectionKind k,bool primitive,size_t n,size_t bound,ElementCodec fn,void* ctx,Xcdr2MapProfile profile){
    // 헤더와 본문을 함께 Rollback한다.
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    // count 표현 범위와 bound를 콜백 전에 검사한다.
    if(!fn||!valid_kind(k)||!valid_profile(profile)||n>bound||n>std::numeric_limits<uint32_t>::max())return false;
    // XCDR2 nonprimitive만 DHEADER를 가진다.
    const bool delimited=b.version()==CdrVersion::XCDR2&&!primitive;
    size_t marker=0;
    if(delimited&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    // ARRAY 및 printed nonprimitive Map 이외에는 count 기록.
    if(k!=CollectionKind::ARRAY&&!(delimited&&k==CollectionKind::MAP&&profile==Xcdr2MapProfile::XTYPES_1_3_PRINTED)){
        const uint32_t count=static_cast<uint32_t>(n);
        if(!b.write_scalar(&count,4))return false;
    }
    // 콜백은 한 원소 또는 key/value 쌍을 처리한다.
    for(size_t i=0;i<n;++i){
        const size_t p=b.position();
        // delimited Map의 빈 쌍은 무한 반복을 막기 위해 거부한다.
        if(!fn(b,i,ctx)||(delimited&&k==CollectionKind::MAP&&b.position()==p))return false;
    }
    // 본문 완료 후 DHEADER 길이 패치.
    return !delimited||Xcdr2Codec::end_delimited(b,marker);
    }());
}
namespace {
/// @brief 현재 경계 내 원소를 읽고 성공 시 out에 개수 반환.
bool read_body(CdrBuffer& b,CollectionKind k,bool delimited,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& out,Xcdr2MapProfile profile,size_t min_bytes){
    size_t n=array_count;
    // printed Map은 count 없이 DHEADER 끝까지 반복한다.
    if(delimited&&k==CollectionKind::MAP&&profile==Xcdr2MapProfile::XTYPES_1_3_PRINTED){
        n=0;
        while(b.remaining()){
            const size_t p=b.position();
            // 콜백 전에 예산 차감. 최소 바이트와 양수 진행을 확인한다.
            if(n>=bound||b.remaining()<min_bytes||!b.consume_elements(1)||!fn(b,n,ctx)||b.position()<=p||b.position()-p<min_bytes)return false;
            ++n;
        }
    }else{
        // ARRAY는 스키마 개수, SEQUENCE/COUNTED MAP은 와이어 count.
        if(k!=CollectionKind::ARRAY){uint32_t count=0;if(!b.read_scalar(&count,4))return false;n=count;}
        // 나눗셈으로 최소 바이트를 검사해 곱셈 overflow 방지.
        if(n>bound||(min_bytes&&n>b.remaining()/min_bytes)||!b.consume_elements(n))return false;
        // counted 원소는 0바이트 가능하나 역방향 이동은 금지한다.
        for(size_t i=0;i<n;++i){
            const size_t p=b.position();
            if(b.remaining()<min_bytes||!fn(b,i,ctx)||b.position()<p||b.position()-p<min_bytes||(delimited&&k==CollectionKind::MAP&&b.position()==p))return false;
        }
    }
    // delimited Collection은 정확히 소진해야 한다.
    if(delimited&&b.remaining()!=0)return false;
    out=n;return true;
}
}
/// @brief printed 정책의 기존 읽기 overload.
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count){
    return read(b,k,primitive,array_count,bound,fn,ctx,count,Xcdr2MapProfile::XTYPES_1_3_PRINTED);
}
/// @brief 기존 최소 원소 길이 0을 유지하는 overload.
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count,Xcdr2MapProfile profile){
    return read(b,k,primitive,array_count,bound,fn,ctx,count,profile,0);
}
/// @brief min_bytes 하한을 포함한 읽기. 스트림과 count 보존, ctx 별도 staging.
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count,Xcdr2MapProfile profile,size_t min_bytes){
    // count 출력과 입력 저장소 겹침 방지.
    if(b.aliases(&count,sizeof(count)))return false;
    // 프레이밍, 예산, 반복 읽기 실패를 하나의 트랜잭션으로 처리한다.
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    size_t result=0;
    const bool ok=[&]()->bool{
    if(!fn||!valid_kind(k)||!valid_profile(profile))return false;
    const bool delimited=b.version()==CdrVersion::XCDR2&&!primitive;
    if(!delimited)return read_body(b,k,false,array_count,bound,fn,ctx,result,profile,min_bytes);
    size_t end=0;
    // DHEADER 경계 밖의 콜백 읽기를 차단한다.
    if(!Xcdr2Codec::read_delimited_body(b,end))return false;
    CdrBuffer::ScopedReadLimit guard(b,end);
    return guard.valid()&&read_body(b,k,true,array_count,bound,fn,ctx,result,profile,min_bytes);
    }();
    // 제한 가드 소멸 후 commit, 성공 후 count 반영.
    if(!tx.commit(ok))return false;
    count=result;return true;
}
}
