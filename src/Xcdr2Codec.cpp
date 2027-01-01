// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Xcdr2Codec.h"
#include <limits>
namespace dds::cdr {
/// @brief DHEADER 길이 자리표시자(4바이트)를 기록하고 패치 위치를 반환한다.
bool Xcdr2Codec::begin_delimited(CdrBuffer& b,size_t& marker){
    // XCDR2 및 독립 marker 출력만 허용한다.
    if(b.version()!=CdrVersion::XCDR2||b.aliases(&marker,sizeof(marker)))return false;
    const uint32_t zero=0;
    // 정렬 패딩을 포함한 scalar 쓰기 성공 후 마지막 4바이트의 시작 위치를 계산한다.
    if(!b.write_scalar(&zero,4)) return false;
    marker=b.position()-4; return true;
}
/// @brief DHEADER 이후에 기록된 길이를 계산해 32비트 길이 필드에 반영한다.
bool Xcdr2Codec::end_delimited(CdrBuffer& b,size_t marker){
    if(b.version()!=CdrVersion::XCDR2)return false;
    // marker 범위를 먼저 검사하여 unsigned 뺄셈 underflow를 방지한다.
    if(marker>b.position() || b.position()-marker<4) return false;
    // DHEADER 자체는 본문 길이에 포함하지 않는다.
    const size_t n=b.position()-marker-4;
    // 32비트 길이 상한 및 patch_u32의 활성 가드 보호 범위를 적용한다.
    return n<=std::numeric_limits<uint32_t>::max() && b.patch_u32(marker,static_cast<uint32_t>(n));
}
/// @brief DHEADER를 읽어 유효한 본문 끝 절대 위치를 반환한다.
bool Xcdr2Codec::read_delimited(CdrBuffer& b,size_t& end){
    if(b.version()!=CdrVersion::XCDR2||b.aliases(&end,sizeof(end)))return false;
    // 독립 읽기 가드에서 검사하며 중첩 깊이도 확인한다.
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    size_t result=0;
    // 본문 길이 검사와 commit 모두 성공한 뒤 외부 end를 갱신한다.
    if(!read_delimited_body(b,result)||!tx.commit(true))return false;
    end=result;return true;
}
/// @brief 이미 활성화된 읽기 가드 내부에서 DHEADER를 읽는다. 추가 가드를 만들지 않는다.
bool Xcdr2Codec::read_delimited_body(CdrBuffer& b,size_t& end){
    uint32_t n=0;
    // 버전, 32비트 길이 읽기 및 현재 범위 내 본문 존재를 검증한다.
    if(b.version()!=CdrVersion::XCDR2||!b.read_scalar(&n,4)||n>b.remaining())return false;
    end=b.position()+n;return true;
}
/// @brief EMHEADER의 MU/LC/28비트 ID 및 LC4 길이를 원자적으로 기록한다.
bool Xcdr2Codec::write_member_header(CdrBuffer& b,uint32_t id,bool mu,uint8_t lc,uint32_t length){
    if(b.version()!=CdrVersion::XCDR2)return false;
    // 두 필드 중 하나라도 실패하면 전체 헤더를 복원한다.
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    // 예약 ID 및 3비트 LC 범위를 검증한다.
    if(id>=0x0fffffffu || lc>7) return false;
    // bit31 MU, bit28~30 LC, bit0~27 ID를 하나의 word에 조립한다.
    const uint32_t h=(mu?0x80000000u:0u)|(static_cast<uint32_t>(lc)<<28)|id;
    // LC4만 별도 길이를 기록한다. LC5~7 NEXTINT는 멤버 본문에 포함된다.
    return b.write_scalar(&h,4) && (lc!=4 || b.write_scalar(&length,4));
    }());
}
/// @brief EMHEADER와 길이 코드를 해석하여 멤버 끝을 반환한다.
bool Xcdr2Codec::read_member_header(CdrBuffer& b,MemberHeader& out){
    // 버전과 출력 alias를 검증하고 외부 출력 반영을 지연한다.
    if(b.version()!=CdrVersion::XCDR2||b.aliases(&out,sizeof(out)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    // 정렬된 4바이트 헤더를 읽는다. 실패 시 가드가 상태를 복원한다.
    uint32_t h=0;
    if(!b.read_scalar(&h,4)) return false;
    // ID/MU를 분리한 뒤 예약된 INVALID ID를 거부한다.
    MemberHeader m; m.id=h&0x0fffffffu; m.must_understand=(h>>31)!=0;
    if(m.id==0x0fffffffu)return false;
    // 세 비트 길이 코드를 추출한다.
    m.length_code=static_cast<uint8_t>((h>>28)&7u);
    size_t n=0;
    // LC0~3은 각각 고정 길이 1, 2, 4, 8바이트이다.
    if(m.length_code<=3) n=size_t(1)<<m.length_code;
    else {
        // NEXTINT의 위치를 기억하고 32비트 값을 읽는다.
        const size_t p=b.position();
        uint32_t next=0;
        if(!b.read_scalar(&next,4)) return false;
        // LC4는 NEXTINT 자체를 제외한 payload 바이트 수를 의미한다.
        if(m.length_code==4) n=next;
        else {
            // LC5~7은 NEXTINT 뒤 원소 크기가 각각 1/4/8인 본문 길이 규칙이다.
            const size_t width=m.length_code==5?1u:m.length_code==6?4u:8u;
            // 곱셈 전에 남은 바이트를 width로 나누어 overflow 및 범위 초과를 검사한다.
            if(next>b.remaining()/width || !b.seek(p)) return false;
            // NEXTINT도 본문에 포함되므로 그 위치로 되돌아가 4바이트를 더한다.
            n=4+static_cast<size_t>(next)*width;
        }
    }
    // 계산한 멤버 전체 범위가 활성 읽기 경계를 넘지 않아야 한다.
    if(n>b.remaining()) return false;
    m.end=b.position()+n;
    // 스트림 commit 성공 후 독립 MemberHeader를 반영한다.
    if(!tx.commit(true))return false;
    out=m;return true;
}
}
