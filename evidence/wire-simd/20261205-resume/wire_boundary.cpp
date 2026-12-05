#include <dds/cdr/detail/UnicodeValidation.h>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>
using namespace dds::cdr::detail;
// Independent state machine for the existing marker policy and UTF-16 pairing.
static bool reference(const std::u16string& s, bool strict) {
    if (!s.empty() && (s.front()==0xfeff || s.front()==0xfffe || s.back()==0)) return false;
    if (!strict) return true;
    bool waiting=false;
    for (uint32_t u:s) {
        const bool high=(u/1024)==54, low=(u/1024)==55;
        if (waiting) { if (!low) return false; waiting=false; }
        else if (high) waiting=true;
        else if (low) return false;
    }
    return !waiting;
}
static uint64_t checks=0;
static void verify(const std::u16string& s, size_t offset) {
    for(bool strict:{false,true}) {
        const bool expected=reference(s,strict);
        if(valid_utf16_string(s,strict)!=expected) std::abort();
        ++checks;
        for(bool little:{false,true}) {
            // No trailing slack: ASan can detect a vector read past the buffer.
            std::vector<uint8_t> b(offset+2*s.size());
            auto* p=b.empty()?nullptr:b.data()+offset;
            for(size_t i=0;i<s.size();++i) {
                p[2*i+(little?0:1)]=static_cast<uint8_t>(s[i]);
                p[2*i+(little?1:0)]=static_cast<uint8_t>(s[i]>>8);
            }
            if(valid_utf16_wire(p,s.size(),little,strict)!=expected) {
                std::cerr<<"mismatch size="<<s.size()<<" offset="<<offset<<" little="<<little<<" strict="<<strict<<'\n';
                std::abort();
            }
            ++checks;
        }
    }
}
int main() {
    for(uint32_t u=0;u<=0xffff;++u) {
        verify(std::u16string(1,static_cast<char16_t>(u)),u%16);
        for(size_t pos:{size_t(0),size_t(7),size_t(8),size_t(16)}) {
            std::u16string s(17,u'A');s[pos]=static_cast<char16_t>(u);verify(s,u%16);
        }
    }
    // All valid surrogate pairs cross the first SIMD block boundary.
    for(uint32_t high=0xd800;high<=0xdbff;++high)
    for(uint32_t low=0xdc00;low<=0xdfff;++low) {
        std::u16string s(17,u'\ud55c');s[7]=static_cast<char16_t>(high);s[8]=static_cast<char16_t>(low);
        verify(s,(high+low)%16);
    }
    const char16_t units[]={0,1,u'A',u'\ud55c',0xd7ff,0xd800,0xdbff,0xdc00,0xdfff,0xe000,0xfeff,0xfffe,0xffff};
    for(size_t n=0;n<=33;++n) for(size_t off=0;off<16;++off) {
        verify(std::u16string(n,u'A'),off);
        for(size_t pos=0;pos<n;++pos) for(auto u:units) {
            std::u16string s(n,u'\ud55c');s[pos]=u;verify(s,off);
            if(pos+1<n) for(auto v:units) {s[pos+1]=v;verify(s,off);}
        }
    }
    std::mt19937 rng(20261205);
    for(size_t k=0;k<100000;++k) {
        std::u16string s(rng()%257,u'A');
        for(auto& u:s) u=static_cast<char16_t>((k%3==0)?rng()%65536:(k%3==1?0xac00+rng()%11172:65+rng()%26));
        verify(s,k%16);
    }
    std::cout<<"PASS: "<<checks<<" independent host/wire Basic/Strict checks\n";
}
