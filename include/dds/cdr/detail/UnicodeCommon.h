// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "Optimizations.h"

namespace dds::cdr::detail {
// SSE2는 이미 확인한 접두부 다음부터, 공통 구현은 처음부터 검사한다.
// 두 경우 모두 같은 루프에서 NUL, 잘못된 연속 바이트와 범위 초과를 거부한다.
namespace unicode_portable {
#if defined(DDS_CDR_DETAIL_USE_SSE2)
inline bool valid_utf8_tail(const uint8_t* p,std::size_t size,std::size_t i) noexcept {
#else
inline bool valid_utf8_string(const char* data,std::size_t size) noexcept {
    const auto* p=reinterpret_cast<const uint8_t*>(data);
    std::size_t i=0;
    // Accelerate a long ASCII prefix without repeatedly probing words in
    // mixed UTF-8 text. Both masks are independent of host byte order.
    // memcpy is safe for unaligned input; the scalar path handles the
    // first suspect word and all remaining bytes.
    // Portable UTF-8은 긴 ASCII prefix에 대해서만 SWAR를 사용한다.
    if(size>=32){
        constexpr uint64_t high=0x8080808080808080ULL;
        constexpr uint64_t ones=0x0101010101010101ULL;
        while(size-i>=sizeof(uint64_t)){
            uint64_t w;
            // memcpy로 비정렬 바이트를 실제 uint64_t 객체로 읽는다.
            std::memcpy(&w,p+i,sizeof(w));
            // 각 바이트의 high bit와 zero-byte 검출 식으로 ASCII/NUL 여부를 동시에 판별한다.
            if((w&high)||((w-ones)&~w&high))break;
            i+=sizeof(w);
        }
    }
#endif
    // SIMD/SWAR 이후 남은 범위는 scalar 방식으로 완전히 검증한다.
    while(i<size){
        const uint8_t a=p[i++];
        if(a==0)return false;
        if(a<0x80)continue;
        // 고립 continuation과 C0/C1을 거부한다.
        if(a<0xc2)return false;
        // 2바이트 인코딩은 정확히 하나의 continuation이 필요하다.
        if(a<=0xdf){
            if(size-i<1||(p[i]&0xc0)!=0x80)return false;
            ++i;
        // 3바이트 인코딩은 길이와 두 continuation, E0/ED 범위 조건을 확인한다.
        }else if(a<=0xef){
            if(size-i<2)return false;
            const uint8_t b=p[i],c=p[i+1];
            if((b&0xc0)!=0x80||(c&0xc0)!=0x80||
               (a==0xe0&&b<0xa0)||(a==0xed&&b>=0xa0))return false;
            i+=2;
        // 4바이트 인코딩은 F0~F4 lead와 세 continuation, F0/F4 범위 조건을 확인한다.
        }else if(a<=0xf4){
            if(size-i<3)return false;
            const uint8_t b=p[i],c=p[i+1],d=p[i+2];
            if((b&0xc0)!=0x80||(c&0xc0)!=0x80||(d&0xc0)!=0x80||
               (a==0xf0&&b<0x90)||(a==0xf4&&b>=0x90))return false;
            i+=3;
        }else return false;
    }
    return true;
}
} // namespace unicode_portable

// XTypes 1.3 §7.4.1.1.2: no wire BOM or terminating NUL.
// With no separate marker metadata, treat a leading FEFF/FFFE or trailing
// NUL as a forbidden marker in this strict profile. Interior FEFF and NUL
// are counted character data; a valid surrogate pair is accepted.
/// @brief wide marker 정책을 검사한다. size는 코드 단위 수이며 unit(i)는 값을 반환한다.
template<class Unit>
inline bool valid_utf16_markers(std::size_t size,Unit unit) noexcept {
    // 빈 문자열은 허용한다. 선두 BOM/역순 BOM과 끝 NUL은 Basic에서도 거부한다.
    return !size||(unit(0)!=0xfeff&&unit(0)!=0xfffe&&unit(size-1)!=0);
}
/// @brief scalar UTF-16 참조 검증 경로. unit 콜백에서 코드 단위를 얻는다.
template<class Unit>
inline bool valid_utf16_units(std::size_t size,Unit unit) noexcept {
    if(!size)return true;
    if(!valid_utf16_markers(size,unit))return false;
    // High surrogate는 즉시 Low surrogate와 쌍을 이루어야 한다. 단독 Low도 거부한다.
    for(std::size_t i=0;i<size;++i){
        const char16_t c=unit(i);
        if(c>=0xd800&&c<=0xdbff){
            if(++i==size)return false;
            const char16_t next=unit(i);
            if(next<0xdc00||next>0xdfff)return false;
        }else if(c>=0xdc00&&c<=0xdfff)return false;
    }
    return true;
}
}
