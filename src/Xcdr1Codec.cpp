// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
/// @brief 버전과 Endian 일치를 요구하는 XCDR1 RTPS PLAIN 기록 편의 함수.
bool Xcdr1Codec::write_plain_header(CdrBuffer& b,Endianness e){
    return b.version()==CdrVersion::XCDR1 && b.endianness()==e && write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS);
}
/// @brief 기본 STRICT 정책으로 PLAIN 헤더를 읽는다.
bool Xcdr1Codec::read_plain_header(CdrBuffer& b,Endianness& e){
    return read_plain_header(b,e,RtpsOptionsPolicy::STRICT);
}
/// @brief PLAIN 여부까지 먼저 검사해 잘못된 인코딩으로 스트림을 변경하지 않는다.
bool Xcdr1Codec::read_plain_header(CdrBuffer& b,Endianness& e,RtpsOptionsPolicy policy){
    // 출력 Endian 객체가 입력과 겹치는 경우를 거부한다.
    if(b.aliases(&e,sizeof(e)))return false;
    Encapsulation h;
    // 검사 결과가 XCDR1 PLAIN이고 버퍼 설정과 일치할 때만 헤더를 소비한다.
    if(!inspect_encapsulation(b.input_data(),b.remaining(),WireContext::RTPS,h,policy) ||
       h.version!=CdrVersion::XCDR1 || h.encoding!=Encoding::PLAIN ||
       !read_encapsulation(b,WireContext::RTPS,h,policy)) return false;
    // 전체 작업 성공 후 출력 Endian을 갱신한다.
    e=h.endian; return true;
}
/// @brief XCDR1 short/extended 파라미터 헤더를 원자적으로 기록한다.
bool Xcdr1Codec::write_parameter_header(CdrBuffer& b,uint32_t id,bool mu,uint32_t length){
    // 여러 필드 기록 중 실패하면 헤더 앞의 스트림 상태로 복원한다.
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    // 버전 및 예약된 MEMBER_ID_INVALID 이상을 거부한다.
    if(b.version()!=CdrVersion::XCDR1 || id>=0x0fffffffu) return false;
    // Align the parameter header as a 4-byte unit.
    // short ID/16비트 길이에 맞는 경우 4바이트 정렬된 두 uint16 필드를 한 scalar로 기록한다.
    if(id<=0x3f00u && length<=0xffffu){
        // 와이어에서 PID가 먼저, slength가 뒤에 위치하도록 Endian별 word를 구성한다.
        const uint32_t h=b.endianness()==Endianness::LITTLE?
            (length<<16)|(mu?0x4000u:0u)|id:
            ((id|(mu?0x4000u:0u))<<16)|length;
        return b.write_scalar(&h,4);
    }
    // PID_EXTENDED와 slength=8을 기록하고 뒤에 member ID/MU, 32비트 길이를 둔다.
    const uint32_t h=b.endianness()==Endianness::LITTLE?0x00087f01u:0x7f010008u;
    const uint32_t member=id|(mu?0x40000000u:0u);
    // 모든 필드가 성공해야 외부 트랜잭션을 commit한다.
    return b.write_scalar(&h,4)&&b.write_scalar(&member,4)&&b.write_scalar(&length,4);
    }());
}
/// @brief XCDR1 PID_SENTINEL 및 0 길이를 기록한다. 본문 종료 판단은 호출자가 한다.
bool Xcdr1Codec::write_sentinel(CdrBuffer& b){
    if(b.version()!=CdrVersion::XCDR1) return false;
    // 두 uint16 필드의 와이어 순서를 유지하기 위해 Endian별 word를 조립한다.
    const uint32_t h=b.endianness()==Endianness::LITTLE?0x00007f02u:0x7f020000u;
    return b.write_scalar(&h,4);
}
/// @brief 표준 STRICT 프로파일로 다음 파라미터 헤더를 읽는다.
bool Xcdr1Codec::read_parameter_header(CdrBuffer& b,ParameterHeader& out){
    return read_parameter_header(b,out,Xcdr1ParameterProfile::STRICT);
}
/// @brief 예약/레거시 헤더 정책에 따라 다음 해석 가능한 헤더를 찾아 반환한다.
bool Xcdr1Codec::read_parameter_header(CdrBuffer& b,ParameterHeader& out,Xcdr1ParameterProfile profile){
    // 미정의 프로파일과 전체 입력에 겹치는 출력 객체를 거부한다.
    if(profile!=Xcdr1ParameterProfile::STRICT&&profile!=Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE)return false;
    if(b.aliases(&out,sizeof(out)))return false;
    // 건너뛴 헤더의 작업 예산까지 실패 시 복원되도록 읽기 가드를 사용한다.
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid()||b.version()!=CdrVersion::XCDR1) return false;
    // PID_IGNORE 또는 건너뛸 수 있는 예약 헤더 이후에도 다음 헤더를 계속 검사한다.
    for(;;){
    uint32_t h=0;
    // 정렬된 4바이트 short 헤더를 읽고 현재 와이어 Endian으로 두 필드를 분리한다.
    if(!b.read_scalar(&h,4)) return false;
    const bool le=b.endianness()==Endianness::LITTLE;
    const uint32_t pid=le?h&0xffffu:h>>16;
    uint32_t length=le?h>>16:h&0xffffu;
    // 구현 전용 비트, MU 및 하위 14비트 식별자를 분리한다.
    const bool impl=(pid&0x8000u)!=0;
    const bool mu=(pid&0x4000u)!=0;
    const uint32_t short_id=pid&0x3fffu;
    // XTypes 1.3 7.4.1.2.1/Table 34: implementation-specific PIDs
    // never denote the OMG reserved markers, even when the low bits match.
    // Every ignored header is charged to the same bounded decode budget.
    // skip도 작업량 1을 소비한다. 남은 바이트 비교 후에만 커서를 증가시킨다.
    auto skip=[&](){return b.consume_elements(1)&&length<=b.remaining()&&b.seek(b.position()+length);};
    // OpenDDS 3.34 writes both short flags unconditionally, including
    // the outer extended marker. Keep MU for unknown-member rejection;
    // never reinterpret implementation-specific reserved markers.
    // 레거시는 호출자가 명시했으며 두 플래그가 모두 켜진 허용 범위만 특례 처리한다.
    const bool legacy=profile==Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE
        &&impl&&mu&&short_id<=0x3f01u;
    // 구현 전용 또는 미지원 예약 헤더는 MU면 실패, 아니면 bounded skip한다.
    if((impl&&!legacy)||short_id>=0x3f04u){
        if(mu||!skip())return false;
        continue;
    }
    // 표준 PID_IGNORE는 길이 범위를 확인한 뒤 건너뛴다.
    if(short_id==0x3f03u){
        if(!skip())return false;
        continue;
    }
    // 파싱 중에는 독립 임시 헤더를 사용한다.
    ParameterHeader p;
    // 종료 헤더의 길이는 반드시 0이어야 한다.
    if(short_id==0x3f02u){if(length)return false;p.sentinel=true;}
    else if(short_id==0x3f01u){
        uint32_t member=0;
        // The outer PID's MU is not the extended member's MU (Figure 24).
        // The two unspecified high bits remain unsupported in this profile.
        // 확장 길이는 정확히 8이어야 한다. 미지원 flag 비트와 잘린 필드를 거부한다.
        if(length!=8||!b.read_scalar(&member,4)||!b.read_scalar(&length,4)||(member&0x30000000u))return false;
        // 확장 멤버 자체의 ID와 MU를 추출한다. 외부 PID의 MU와 구분한다.
        p.id=member&0x0fffffffu;p.must_understand=(member&0x40000000u)!=0;
        // This legacy writer never encodes schema MU reliably. Refuse unknown
        // members rather than guessing that an unmarked long ID is optional.
        // 레거시의 MU 표현을 신뢰하지 않고 unknown 멤버를 보수적으로 필수 처리한다.
        if(legacy)p.must_understand=true;
        // 구현 전용 extended 멤버는 필수 여부를 검사하고 선택적이면 건너뛴다.
        if(member&0x80000000u){
            if(p.must_understand||!skip())return false;
            continue;
        }
    }else{
        // 일반 short 멤버의 ID와 MU를 그대로 사용한다.
        p.id=short_id;p.must_understand=mu;
    }
    // Application MEMBER_ID_INVALID is never a member on the wire. Keep
    // the separate implementation-specific non-MU skip policy above.
    // 예약 ID와 현재 읽기 범위를 넘는 payload를 거부한다.
    if(p.id==0x0fffffffu||length>b.remaining())return false;
    // 길이가 remaining 이하이므로 끝 위치 덧셈이 유효 범위 내이다.
    p.end=b.position()+length;
    // 가드 commit 후에만 호출자의 헤더를 변경한다.
    if(!tx.commit(true))return false;
    out=p;return true;
    }
}
}
