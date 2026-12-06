#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
// SSE2 대상에서만 intrinsic을 사용한다. 같은 프로그램의 모든 포함 TU는 설정이 일치해야 한다.
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define DDS_CDR_DETAIL_SSE2 1
#endif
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
#if defined(DDS_CDR_DETAIL_SSE2)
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
#else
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
#if defined(DDS_CDR_DETAIL_SSE2)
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
#endif
#if !defined(DDS_CDR_DETAIL_SSE2)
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
#endif
/// @brief 호스트 u16string의 marker 및 선택적 Unicode 인코딩 검증.
inline bool valid_utf16_string(const std::u16string& s,bool strict=true) noexcept {
    const auto unit=[&](std::size_t i){return s[i];};
    // Basic은 marker 정책만 검사한다. 유효한 Unicode는 호출자 전제이다.
    if(!strict)return valid_utf16_markers(s.size(),unit);
#if defined(DDS_CDR_DETAIL_SSE2)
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
#else
    return valid_utf16_portable(reinterpret_cast<const uint8_t*>(s.data()),s.size(),false,unit);
#endif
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
#if defined(DDS_CDR_DETAIL_SSE2)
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
#else
    // Portable 경로는 실제 호스트 Endian을 알아낸 뒤 wire와 다른지 전달한다.
    const uint16_t one=1;
    const bool host_little=*reinterpret_cast<const uint8_t*>(&one)==1;
    return valid_utf16_portable(p,count,little!=host_little,unit);
#endif
}
}

// 내부 feature 선택 매크로가 외부 헤더에 누출되지 않게 제거한다.
#ifdef DDS_CDR_DETAIL_SSE2
#undef DDS_CDR_DETAIL_SSE2
#endif
