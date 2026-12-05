#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
namespace dds::cdr::detail {
// Validate Unicode scalar encodings, not normalization or language.
// Narrow CDR strings have no embedded NUL; the framing codec handles the
// required final NUL separately. Noncharacters are not generally rejected.
inline bool valid_utf8_string(const char* data,std::size_t size) noexcept {
    const auto* p=reinterpret_cast<const uint8_t*>(data);
    std::size_t i=0;
    // Accelerate a long ASCII prefix without repeatedly probing words in
    // mixed UTF-8 text. Both masks are independent of host byte order.
    // memcpy is safe for unaligned input; the scalar path handles the
    // first suspect word and all remaining bytes.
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
    while(i<size){
        const uint8_t a=p[i++];
        if(a==0)return false;
        if(a<0x80)continue;
        std::size_t tail=0;
        uint8_t low=0x80,high=0xbf;
        if(a>=0xc2&&a<=0xdf)tail=1;
        else if(a>=0xe0&&a<=0xef){
            tail=2;
            if(a==0xe0)low=0xa0; // reject overlong
            if(a==0xed)high=0x9f; // reject surrogate code points
        }else if(a>=0xf0&&a<=0xf4){
            tail=3;
            if(a==0xf0)low=0x90;
            if(a==0xf4)high=0x8f; // <= U+10FFFF
        }else return false;
        if(tail>size-i||p[i]<low||p[i]>high)return false;
        for(std::size_t j=1;j<tail;++j)if((p[i+j]&0xc0)!=0x80)return false;
        i+=tail;
    }
    return true;
}
// XTypes 1.3 §7.4.1.1.2: no wire BOM or terminating NUL.
// With no separate marker metadata, treat a leading FEFF/FFFE or trailing
// NUL as a forbidden marker in this strict profile. Interior FEFF and NUL
// are counted character data; a valid surrogate pair is accepted.
template<class Unit>
inline bool valid_utf16_units(std::size_t size,Unit unit) noexcept {
    if(!size)return true;
    if(unit(0)==0xfeff||unit(0)==0xfffe||unit(size-1)==0)return false;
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
inline bool valid_utf16_string(const std::u16string& s) noexcept {
    return valid_utf16_units(s.size(),[&](std::size_t i){return s[i];});
}
// Read unaligned wire units as bytes, never through a typed pointer.
inline bool valid_utf16_wire(const uint8_t* p,std::size_t count,bool little) noexcept {
    return valid_utf16_units(count,[&](std::size_t i){
        const auto* q=p+2*i;
        return static_cast<char16_t>(little?(uint16_t(q[1])<<8)|q[0]:(uint16_t(q[0])<<8)|q[1]);
    });
}
}
