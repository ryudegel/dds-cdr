#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define DDS_CDR_DETAIL_SSE2 1
#endif
namespace dds::cdr::detail {
// Validate Unicode scalar encodings, not normalization or language.
// Narrow CDR strings have no embedded NUL; the framing codec handles the
// required final NUL separately. Noncharacters are not generally rejected.
inline bool valid_utf8_string(const char* data,std::size_t size) noexcept {
    const auto* p=reinterpret_cast<const uint8_t*>(data);
    std::size_t i=0;
#if defined(DDS_CDR_DETAIL_SSE2)
    // Preserve the original single-mask fast path for pure ASCII and long
    // ASCII prefixes. Enter the mixed-block validator only after a suspect.
    if(size>=32){
        const auto zero=_mm_setzero_si128();
        while(size-i>=16){
            const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i));
            if(_mm_movemask_epi8(_mm_or_si128(x,_mm_cmpeq_epi8(x,zero))))break;
            i+=16;
        }
    }
    // The bit masks encode UTF-8 byte classes and expected continuation
    // positions. A carry transports up to three expected bytes across blocks.
    if(size-i>=32){
        const auto zero=_mm_setzero_si128();
        const auto c0=_mm_set1_epi8(static_cast<char>(0xc0));
        const auto c2=_mm_set1_epi8(static_cast<char>(0xc2));
        const auto e0=_mm_set1_epi8(static_cast<char>(0xe0));
        const auto ed=_mm_set1_epi8(static_cast<char>(0xed));
        const auto f0=_mm_set1_epi8(static_cast<char>(0xf0));
        const auto f4=_mm_set1_epi8(static_cast<char>(0xf4));
        const auto a0=_mm_set1_epi8(static_cast<char>(0xa0));
        const auto n90=_mm_set1_epi8(static_cast<char>(0x90));
        unsigned carry=0;
        while(size-i>=17){
            const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i));
            const unsigned high=static_cast<unsigned>(_mm_movemask_epi8(x));
            if(_mm_movemask_epi8(_mm_cmpeq_epi8(x,zero)))return false;
            if(!high){if(carry)return false;i+=16;continue;}
            const unsigned cont=static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpgt_epi8(c0,x)));
            const unsigned lead=high&~cont;
            const unsigned lead3=lead&~static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpgt_epi8(e0,x)));
            const unsigned lead4=lead&~static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpgt_epi8(f0,x)));
            const unsigned expected=carry|(lead<<1)|(lead3<<2)|(lead4<<3);
            if((expected&0xffffu)!=cont)return false;
            const auto invalid=_mm_or_si128(_mm_cmpgt_epi8(c2,x),_mm_cmpgt_epi8(x,f4));
            if(lead&static_cast<unsigned>(_mm_movemask_epi8(invalid)))return false;
            // The overlapping load is safe because at least 17 bytes remain.
            // It checks the restricted second byte even across a block edge.
            const auto y=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+i+1));
            const auto lt_a0=_mm_cmpgt_epi8(a0,y);
            const auto lt_90=_mm_cmpgt_epi8(n90,y);
            const auto bad3=_mm_or_si128(_mm_and_si128(_mm_cmpeq_epi8(x,e0),lt_a0),
                _mm_andnot_si128(lt_a0,_mm_cmpeq_epi8(x,ed)));
            const auto bad4=_mm_or_si128(_mm_and_si128(_mm_cmpeq_epi8(x,f0),lt_90),
                _mm_andnot_si128(lt_90,_mm_cmpeq_epi8(x,f4)));
            if(_mm_movemask_epi8(_mm_or_si128(bad3,bad4)))return false;
            carry=expected>>16;
            i+=16;
        }
        // Only continuation bytes from the final block can be pending here.
        while(carry){
            if(i==size||(p[i]&0xc0)!=0x80)return false;
            ++i;carry>>=1;
        }
    }
#else
    // Accelerate the ASCII prefix. Both masks are independent of host byte
    // order; memcpy is safe for unaligned input.
    if(size>=32){
        constexpr uint64_t high=0x8080808080808080ULL;
        constexpr uint64_t ones=0x0101010101010101ULL;
        while(size-i>=sizeof(uint64_t)){
            uint64_t w;
            std::memcpy(&w,p+i,sizeof(w));
            if((w&high)||((w-ones)&~w&high))break;
            i+=sizeof(w);
        }
    }
 #endif
    while(i<size){
        const uint8_t a=p[i++];
        if(a==0)return false;
        if(a<0x80){
#if !defined(DDS_CDR_DETAIL_SSE2)
            // Re-enter only after an ASCII byte and another ASCII candidate.
            // Dense multibyte text stays on the scalar path.
            if(size-i>=8&&p[i]&&p[i]<0x80){
                constexpr uint64_t high=0x8080808080808080ULL;
                constexpr uint64_t ones=0x0101010101010101ULL;
                while(size-i>=8){
                    uint64_t w;
                    std::memcpy(&w,p+i,8);
                    if((w&high)||((w-ones)&~w&high))break;
                    i+=8;
                }
            }
#endif
            continue;
        }
        if(a<0xc2)return false;
        if(a<=0xdf){
            if(size-i<1||(p[i]&0xc0)!=0x80)return false;
            ++i;
        }else if(a<=0xef){
            if(size-i<2)return false;
            const uint8_t b=p[i],c=p[i+1];
            if((b&0xc0)!=0x80||(c&0xc0)!=0x80||
               (a==0xe0&&b<0xa0)||(a==0xed&&b>=0xa0))return false;
            i+=2;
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
template<class Unit>
inline bool valid_utf16_markers(std::size_t size,Unit unit) noexcept {
    return !size||(unit(0)!=0xfeff&&unit(0)!=0xfffe&&unit(size-1)!=0);
}
template<class Unit>
inline bool valid_utf16_units(std::size_t size,Unit unit) noexcept {
    if(!size)return true;
    if(!valid_utf16_markers(size,unit))return false;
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
template<class Unit>
inline bool valid_utf16_mixed(const uint8_t* p,std::size_t count,std::size_t i,bool little,Unit unit) noexcept {
    const auto mask=_mm_set1_epi16(static_cast<short>(little?0xfc00:0x00fc));
    const auto high_tag=_mm_set1_epi16(static_cast<short>(little?0xd800:0x00d8));
    const auto low_tag=_mm_set1_epi16(static_cast<short>(little?0xdc00:0x00dc));
    unsigned carry=0;
    while(count-i>=8){
        const auto x=_mm_and_si128(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+2*i)),mask);
        const unsigned high=static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi16(x,high_tag)));
        const unsigned low=static_cast<unsigned>(_mm_movemask_epi8(_mm_cmpeq_epi16(x,low_tag)));
        const unsigned expected=carry|(high<<2);
        if((expected&0xffffu)!=low)return false;
        carry=expected>>16;
        i+=8;
    }
    if(carry){
        if(i==count||unit(i)<0xdc00||unit(i)>0xdfff)return false;
        ++i;
    }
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
template<class Unit>
inline bool valid_utf16_portable(const uint8_t* p,std::size_t count,bool swapped,Unit unit) noexcept {
    if(!valid_utf16_markers(count,unit))return false;
    const uint64_t mask=swapped?0x00f800f800f800f8ULL:0xf800f800f800f800ULL;
    const uint64_t tag=swapped?0x00d800d800d800d8ULL:0xd800d800d800d800ULL;
    std::size_t i=0;
    while(i<count){
        const auto c=unit(i);
        if(c>=0xd800&&c<=0xdbff){
            if(++i==count||unit(i)<0xdc00||unit(i)>0xdfff)return false;
            ++i;
        }else if(c>=0xdc00&&c<=0xdfff)return false;
        else{
            while(count-i>=4){
                uint64_t w;
                std::memcpy(&w,p+2*i,8);
                w=(w^tag)&mask;
                if((w-0x0001000100010001ULL)&~w&0x8000800080008000ULL)break;
                i+=4;
            }
            // The next suspect word may begin with a surrogate. If the
            // fast loop advanced, inspect that new position on re-entry.
            // Otherwise consume the BMP unit already checked above.
            if(i<count){
                const auto next=unit(i);
                if(next>=0xd800&&next<=0xdfff)continue;
                ++i;
            }
        }
    }
    return true;
}
#endif
inline bool valid_utf16_string(const std::u16string& s,bool strict=true) noexcept {
    const auto unit=[&](std::size_t i){return s[i];};
    if(!strict)return valid_utf16_markers(s.size(),unit);
#if defined(DDS_CDR_DETAIL_SSE2)
    if(!valid_utf16_markers(s.size(),unit))return false;
    const auto mask=_mm_set1_epi16(static_cast<short>(0xf800));
    const auto tag=_mm_set1_epi16(static_cast<short>(0xd800));
    std::size_t i=0;
    while(s.size()-i>=8){
        const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(s.data()+i));
        if(_mm_movemask_epi8(_mm_cmpeq_epi16(_mm_and_si128(x,mask),tag)))break;
        i+=8;
    }
    return valid_utf16_mixed(reinterpret_cast<const uint8_t*>(s.data()),s.size(),i,true,unit);
#else
    return valid_utf16_portable(reinterpret_cast<const uint8_t*>(s.data()),s.size(),false,unit);
#endif
}
// Read unaligned wire units as bytes, never through a typed pointer.
inline bool valid_utf16_wire(const uint8_t* p,std::size_t count,bool little,bool strict=true) noexcept {
    const auto unit=[&](std::size_t i){
        const auto* q=p+2*i;
        return static_cast<char16_t>(little?(uint16_t(q[1])<<8)|q[0]:(uint16_t(q[0])<<8)|q[1]);
    };
    if(!strict)return valid_utf16_markers(count,unit);
#if defined(DDS_CDR_DETAIL_SSE2)
    if(!valid_utf16_markers(count,unit))return false;
    const auto mask=_mm_set1_epi16(static_cast<short>(little?0xf800:0x00f8));
    const auto tag=_mm_set1_epi16(static_cast<short>(little?0xd800:0x00d8));
    std::size_t i=0;
    while(count-i>=8){
        const auto x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p+2*i));
        if(_mm_movemask_epi8(_mm_cmpeq_epi16(_mm_and_si128(x,mask),tag)))break;
        i+=8;
    }
    return valid_utf16_mixed(p,count,i,little,unit);
#else
    const uint16_t one=1;
    const bool host_little=*reinterpret_cast<const uint8_t*>(&one)==1;
    return valid_utf16_portable(p,count,little!=host_little,unit);
#endif
}
}

#ifdef DDS_CDR_DETAIL_SSE2
#undef DDS_CDR_DETAIL_SSE2
#endif
