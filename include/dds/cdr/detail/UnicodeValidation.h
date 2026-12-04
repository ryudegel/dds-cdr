#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
namespace dds::cdr::detail {
// Validate Unicode scalar encodings, not normalization or language.
// Narrow CDR strings have no embedded NUL; the framing codec handles the
// required final NUL separately. Noncharacters are not generally rejected.
inline bool valid_utf8_string(const char* data,std::size_t size) noexcept {
    const auto* p=reinterpret_cast<const uint8_t*>(data);
    std::size_t i=0;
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
inline bool valid_utf16_string(const std::u16string& s) noexcept {
    if(s.empty())return true;
    if(s.front()==0xfeff||s.front()==0xfffe||s.back()==0)return false;
    for(std::size_t i=0;i<s.size();++i){
        const char16_t c=s[i];
        if(c>=0xd800&&c<=0xdbff){
            if(++i==s.size()||s[i]<0xdc00||s[i]>0xdfff)return false;
        }else if(c>=0xdc00&&c<=0xdfff)return false;
    }
    return true;
}
}
