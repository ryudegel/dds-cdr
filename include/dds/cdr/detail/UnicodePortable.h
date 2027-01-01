// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include "UnicodeCommon.h"

namespace dds::cdr::detail::unicode_portable {
// Four code units per word. The zero-lane test can conservatively mark a
// neighboring lane on borrow, but cannot miss a surrogate. A suspect word
// is validated as individual code units, with pair handling across words.
/// @brief Portable SWAR UTF-16 검증. swapped는 와이어 순서가 호스트와 다른지 나타낸다.
/// @pre count*2바이트 읽기 가능, unit(i)는 올바른 순서의 코드 단위를 반환한다.
template<class Unit>
inline bool valid_utf16_portable(const uint8_t* p,std::size_t count,bool swapped,Unit unit) noexcept {
    if(!valid_utf16_markers(count,unit))return false;
    // 16비트 lane의 surrogate 범위를 식별할 마스크/tag를 호스트 순서에 맞춰 준비한다.
    const uint64_t mask=swapped?0x00f800f800f800f8ULL:0xf800f800f800f800ULL;
    const uint64_t tag=swapped?0x00d800d800d800d8ULL:0xd800d800d800d800ULL;
    std::size_t i=0;
    while(i<count){
        // 네 코드 단위씩 읽어 surrogate가 없는 워드를 건너뛴다.
        while(count-i>=4){
            uint64_t w;
            // 비정렬 입력에서도 typed pointer 대신 memcpy를 사용한다.
            std::memcpy(&w,p+2*i,8);
            // surrogate lane은 XOR와 mask 결과가 0이다.
            w=(w^tag)&mask;
            // zero-lane 검사는 인접 borrow로 보수적 false positive가 가능하지만 누락은 없다.
            if((w-0x0001000100010001ULL)&~w&0x8000800080008000ULL)break;
            i+=4;
        }
        if(i==count)break;
        // 의심 워드의 다음 단위를 scalar로 확인한다.
        auto c=unit(i++);
        if(c>=0xd800&&c<=0xdbff){
            // A run of valid pairs needs no word probe between pairs.
            // 연속 High/Low 쌍은 매번 SWAR probe를 하지 않고 반복 검사한다.
            for(;;){
                if(i==count||unit(i)<0xdc00||unit(i)>0xdfff)return false;
                ++i;
                if(i==count)break;
                c=unit(i);
                // 다음 단위가 High가 아니면 소비하지 않고 외부 반복으로 되돌린다.
                if(c<0xd800||c>0xdbff)break;
                ++i;
            }
        }else if(c>=0xdc00&&c<=0xdfff)return false;
    }
    return true;
}
/// @brief 호스트 u16string의 marker 및 선택적 Unicode 인코딩 검증.
inline bool valid_utf16_string(const std::u16string& s,bool strict=true) noexcept {
    const auto unit=[&](std::size_t i){return s[i];};
    // Basic은 marker 정책만 검사한다. 유효한 Unicode는 호출자 전제이다.
    if(!strict)return valid_utf16_markers(s.size(),unit);
    return valid_utf16_portable(reinterpret_cast<const uint8_t*>(s.data()),s.size(),false,unit);
}
// Read unaligned wire units as bytes, never through a typed pointer.
/// @brief count개 wire UTF-16 단위 검사. little은 wire Endian, strict는 인코딩 검사 선택이다.
/// @pre p는 count*2바이트의 유효 불변 범위이며 비정렬 허용. count=0이면 읽지 않는다.
inline bool valid_utf16_wire(const uint8_t* p,std::size_t count,bool little,bool strict=true) noexcept {
    const auto unit=[&](std::size_t i){
        // 두 바이트를 순서에 맞게 조립하므로 char16_t 객체 수명/정렬 가정을 하지 않는다.
        const auto* q=p+2*i;
        return static_cast<char16_t>(little?(uint16_t(q[1])<<8)|q[0]:(uint16_t(q[0])<<8)|q[1]);
    };
    if(!strict)return valid_utf16_markers(count,unit);
    // Portable 경로는 실제 호스트 Endian을 알아낸 뒤 wire와 다른지 전달한다.
    const uint16_t one=1;
    const bool host_little=*reinterpret_cast<const unsigned char*>(&one)==1;
    return valid_utf16_portable(p,count,little!=host_little,unit);
}
}
