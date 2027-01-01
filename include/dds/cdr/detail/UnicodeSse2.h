// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include "Optimizations.h"
#if defined(DDS_CDR_DETAIL_USE_SSE2)
#include "UnicodeCommon.h"
#include <emmintrin.h>

namespace dds::cdr::detail {
// Validate Unicode scalar encodings, not normalization or language.
// Narrow CDR strings have no embedded NUL; the framing codec handles the
// required final NUL separately. Noncharacters are not generally rejected.
/// @brief NUL 없는 UTF-8 payload를 검사한다. size는 바이트 수, data는 유효 입력 범위이다.
/// @return Unicode scalar encoding이면 true. 정규화나 noncharacter 제한은 적용하지 않는다.
inline bool valid_utf8_string(const char* data,std::size_t size) noexcept {
    // 부호 있는 char의 해석 차이를 피하고 실제 바이트 표현을 검사한다.
    const auto* p=reinterpret_cast<const uint8_t*>(data);
    std::size_t i=0;
    // Preserve the original single-mask fast path for pure ASCII and long
    // ASCII prefixes. Enter the mixed-block validator only after a suspect.
    // 충분히 긴 입력에서만 16바이트 ASCII 빠른 경로를 실행한다.
    if(size>=32){
        const auto zero=_mm_setzero_si128();
        while(size-i>=16){
            // 남은 길이를 검사한 후 비정렬 load를 수행한다.
            const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i));
            // 상위 비트 또는 NUL이 있는 블록에서 중단하여 일반 경로로 전달한다.
            if(_mm_movemask_epi8(_mm_or_si128(x,_mm_cmpeq_epi8(x,zero))))break;
            i+=16;
        }
    }
    // The bit masks encode UTF-8 byte classes and expected continuation
    // positions. A carry transports up to three expected bytes across blocks.
    // 혼합 UTF-8 블록 경로는 최소 길이 조건을 충족할 때만 진입한다.
    if(size-i>=32){
        const auto zero=_mm_setzero_si128();
        // signed SIMD 바이트 비교용 분류 경계를 준비한다. C0 미만 음수는 continuation 범위이다.
        const auto c0=_mm_set1_epi8(static_cast<char>(0xc0));
        const auto c2=_mm_set1_epi8(static_cast<char>(0xc2));
        const auto e0=_mm_set1_epi8(static_cast<char>(0xe0));
        const auto ed=_mm_set1_epi8(static_cast<char>(0xed));
        const auto f0=_mm_set1_epi8(static_cast<char>(0xf0));
        const auto f4=_mm_set1_epi8(static_cast<char>(0xf4));
        const auto a0=_mm_set1_epi8(static_cast<char>(0xa0));
        const auto n90=_mm_set1_epi8(static_cast<char>(0x90));
        // 이전 블록의 lead가 다음 블록에 요구하는 continuation 위치 마스크이다.
        unsigned carry=0;
        // 다음 바이트를 포함한 겹친 load가 안전하도록 최소 17바이트를 요구한다.
        while(size-i>=17){
            const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i));
            // 상위 비트가 있는 lane 위치를 추출하고 NUL을 즉시 거부한다.
            const unsigned high=static_cast<unsigned>(_mm_movemask_epi8(x));
            if(_mm_movemask_epi8(_mm_cmpeq_epi8(x,zero)))return false;
            // ASCII 블록은 carry가 없어야 정상이다. 혼합 마스크 계산 없이 진행한다.
            if(!high){if(carry)return false;i+=16;continue;}
            // 80~BF를 continuation으로 분류하고 상위 비트에서 이를 빼서 lead를 얻는다.
            const unsigned cont=static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpgt_epi8(c0,x)));
            const unsigned lead=high&~cont;
            // E0 이상과 F0 이상의 lead 위치를 각각 표시한다. 비정상 lead는 뒤에서 별도 검사한다.
            const unsigned lead3=lead&~static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpgt_epi8(e0,x)));
            const unsigned lead4=lead&~static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpgt_epi8(f0,x)));
            // lead 길이에 맞는 후속 바이트 위치를 shift로 계산하고 이전 블록 carry와 합친다.
            const unsigned expected=carry|(lead<<1)|(lead3<<2)|(lead4<<3);
            // 실제 continuation 위치와 요구 위치가 정확히 같아야 누락/고립 바이트가 없다.
            if((expected&0xffffu)!=cont)return false;
            // C0/C1 overlong lead와 F5~FF 범위 초과 lead를 거부한다.
            const auto invalid=_mm_or_si128(_mm_cmpgt_epi8(c2,x),_mm_cmpgt_epi8(x,f4));
            if(lead&static_cast<unsigned>(_mm_movemask_epi8(invalid)))return false;
            // The overlapping load is safe because at least 17 bytes remain.
            // It checks the restricted second byte even across a block edge.
            // 한 바이트 오른쪽에서 읽어 각 lead의 바로 다음 바이트를 동일 lane에서 검사한다.
            const auto y=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i+1));
            const auto lt_a0=_mm_cmpgt_epi8(a0,y);
            const auto lt_90=_mm_cmpgt_epi8(n90,y);
            // E0의 overlong 및 ED의 surrogate 인코딩을 배제한다.
            const auto bad3=_mm_or_si128(_mm_and_si128(_mm_cmpeq_epi8(x,e0),lt_a0),
                _mm_andnot_si128(lt_a0,_mm_cmpeq_epi8(x,ed)));
            // F0의 overlong 및 F4의 U+10FFFF 초과 인코딩을 배제한다.
            const auto bad4=_mm_or_si128(_mm_and_si128(_mm_cmpeq_epi8(x,f0),lt_90),
                _mm_andnot_si128(lt_90,_mm_cmpeq_epi8(x,f4)));
            if(_mm_movemask_epi8(_mm_or_si128(bad3,bad4)))return false;
            // 16개 lane 너머의 요구 비트를 다음 블록으로 전달한다.
            carry=expected>>16;
            i+=16;
        }
        // Only continuation bytes from the final block can be pending here.
        // 마지막 SIMD 블록에 남은 continuation을 검증한 뒤 scalar tail로 넘어간다.
        while(carry){
            if(i==size||(p[i]&0xc0)!=0x80)return false;
            ++i;carry>>=1;
        }
    }
    return unicode_portable::valid_utf8_tail(p,size,i);
}
// Validate matching high/low lanes, including a pair crossing a block edge.
// Use wire-order masks instead of swapping the input. The caller has already
// consumed a surrogate-free prefix and checked the boundary markers.
/// @brief SSE2 혼합 UTF-16 검증. count와 i는 코드 단위, little은 입력 바이트 순서이다.
/// @pre i 이전은 marker와 비서러게이트 prefix 검증 완료, p는 count*2바이트 유효 범위.
template<class Unit>
inline bool valid_utf16_mixed(const uint8_t* p,std::size_t count,std::size_t i,bool little,Unit unit) noexcept {
    // 호스트 SSE2 lane에서 wire 순서 그대로 비교하도록 마스크와 tag를 선택한다.
    const auto mask=_mm_set1_epi16(static_cast<short>(little?0xfc00:0x00fc));
    const auto high_tag=_mm_set1_epi16(static_cast<short>(little?0xd800:0x00d8));
    const auto low_tag=_mm_set1_epi16(static_cast<short>(little?0xdc00:0x00dc));
    unsigned carry=0;
    // 8개 코드 단위(16바이트)가 남아 있을 때만 읽는다.
    while(count-i>=8){
        const auto x=_mm_and_si128(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+2*i)),mask);
        // movemask는 16비트 lane당 두 개의 동일 비트를 반환한다.
        const unsigned high=static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi16(x,high_tag)));
        const unsigned low=static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi16(x,low_tag)));
        // High 뒤의 Low 위치는 두 비트 이동으로 계산한다. carry는 이전 블록의 마지막 High에 대응한다.
        const unsigned expected=carry|(high<<2);
        // 요구 Low 위치와 실제 Low 위치가 일치해야 하며 고립 Low도 검출된다.
        if((expected&0xffffu)!=low)return false;
        // 블록 경계를 넘는 요구 비트만 다음 반복에 전달한다.
        carry=expected>>16;
        i+=8;
    }
    // 남은 carry가 있으면 scalar tail 첫 단위가 Low여야 한다.
    if(carry){
        if(i==count||unit(i)<0xdc00||unit(i)>0xdfff)return false;
        ++i;
    }
    // 남은 0~7개 단위를 범위 안에서 쌍 단위로 검증한다.
    for(;i<count;++i){
        const auto c=unit(i);
        if(c>=0xd800&&c<=0xdbff){
            if(++i==count||unit(i)<0xdc00||unit(i)>0xdfff)return false;
        }else if(c>=0xdc00&&c<=0xdfff)return false;
    }
    return true;
}
/// @brief 호스트 u16string의 marker 및 선택적 Unicode 인코딩 검증.
inline bool valid_utf16_string(const std::u16string& s,bool strict=true) noexcept {
    const auto unit=[&](std::size_t i){return s[i];};
    // Basic은 marker 정책만 검사한다. 유효한 Unicode는 호출자 전제이다.
    if(!strict)return valid_utf16_markers(s.size(),unit);
    if(!valid_utf16_markers(s.size(),unit))return false;
    const auto mask=_mm_set1_epi16(static_cast<short>(0xf800));
    const auto tag=_mm_set1_epi16(static_cast<short>(0xd800));
    std::size_t i=0;
    // SSE2에서 surrogate 없는 한영 BMP prefix를 빠르게 건너뛴다.
    while(s.size()-i>=8){
        const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(s.data()+i));
        if(_mm_movemask_epi8(_mm_cmpeq_epi16(_mm_and_si128(x,mask),tag)))break;
        i+=8;
    }
    // 첫 surrogate 의심 블록부터 carry 기반 SIMD와 scalar tail을 적용한다.
    return valid_utf16_mixed(reinterpret_cast<const uint8_t*>(s.data()),s.size(),i,true,unit);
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
    if(!valid_utf16_markers(count,unit))return false;
    // wire 순서의 surrogate 범위 마스크로 불필요한 Endian 변환을 피한다.
    const auto mask=_mm_set1_epi16(static_cast<short>(little?0xf800:0x00f8));
    const auto tag=_mm_set1_epi16(static_cast<short>(little?0xd800:0x00d8));
    std::size_t i=0;
    // 남은 범위가 8단위 이상일 때만 SIMD load를 수행한다.
    while(count-i>=8){
        const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+2*i));
        if(_mm_movemask_epi8(_mm_cmpeq_epi16(_mm_and_si128(x,mask),tag)))break;
        i+=8;
    }
    return valid_utf16_mixed(p,count,i,little,unit);
}
}
#endif
