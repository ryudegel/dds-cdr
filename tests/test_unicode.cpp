#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
static std::string bytes(std::initializer_list<uint8_t> x){
    std::string s;for(auto b:x)s.push_back(static_cast<char>(b));return s;
}
static void word(std::vector<uint8_t>& out,uint32_t x,unsigned width,bool le){
    for(unsigned i=0;i<width;++i)out.push_back(static_cast<uint8_t>(x>>(8*(le?i:width-1-i))));
}
static std::vector<uint8_t> narrow(const std::string& s,bool le){
    std::vector<uint8_t> out;word(out,static_cast<uint32_t>(s.size()+1),4,le);
    for(auto c:s)out.push_back(static_cast<uint8_t>(c));
    out.push_back(0);return out;
}
static std::vector<uint8_t> wide(const std::u16string& s,bool le){
    std::vector<uint8_t> out;word(out,static_cast<uint32_t>(s.size()*2),4,le);
    for(auto c:s)word(out,c,2,le);
    return out;
}
int main(){
    const std::vector<std::string> good8={"","ASCII",bytes({0xc2,0x80}),bytes({0xdf,0xbf}),bytes({0xe0,0xa0,0x80}),
        bytes({0xed,0x9f,0xbf}),bytes({0xee,0x80,0x80}),bytes({0xf0,0x90,0x80,0x80}),bytes({0xf4,0x8f,0xbf,0xbf}),
        bytes({0xed,0x95,0x9c,0xea,0xb8,0x80})};
    const std::vector<std::string> bad8={bytes({0}),bytes({0x41,0,0x42}),bytes({0x80}),bytes({0xc0,0x80}),bytes({0xc1,0xbf}),
        bytes({0xc2}),bytes({0xc2,0x41}),bytes({0xe0,0x9f,0xbf}),bytes({0xed,0xa0,0x80}),bytes({0xe2,0x82}),
        bytes({0xe2,0x82,0x41}),bytes({0xf0,0x8f,0xbf,0xbf}),bytes({0xf4,0x90,0x80,0x80}),bytes({0xf5,0x80,0x80,0x80}),bytes({0xff})};
    const std::vector<std::u16string> good16={u"",u"ASCII",{0xac00,0xd55c},{0xd800,0xdc00},{0xdbff,0xdfff},{u'A',0xfeff,u'B'},{u'A',0,u'B'}};
    const std::vector<std::u16string> bad16={{0xfeff,u'A'},{0xfffe,u'A'},{u'A',0},{0},{0xd800},{0xdc00},{0xd800,u'A'},{0xd800,0xd800},{u'A',0xdc00}};
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        const bool le=e==Endianness::LITTLE;
        CdrBuffer b(v,e);
        for(const auto& s:good8){
            const auto raw=narrow(s,le);CdrSizeCalculator size(v);
            check(size.string(s.size())&&size.size()==raw.size());
            check(b.reset_output()&&ValueCodec::write_string(b,s,s.size())&&b.bytes()==raw);
            check(b.borrow_input(raw.data(),raw.size()));
            std::string out="old";check(ValueCodec::read_string(b,out,s.size())&&out==s&&b.remaining()==0);
            for(size_t len=0;len<raw.size();++len){
                check(b.borrow_input(raw.data(),len));out="old";
                check(!ValueCodec::read_string(b,out,s.size())&&out=="old"&&b.position()==0);
            }
            check(b.reset_output());
        }
        for(const auto& s:bad8){
            const uint8_t prefix=7;
            check(b.reset_output()&&b.write_bytes(&prefix,1));
            const auto before=b.bytes();
            check(!ValueCodec::write_string(b,s,s.size())&&b.bytes()==before&&b.position()==1);
            const auto raw=narrow(s,le);check(b.borrow_input(raw.data(),raw.size()));
            std::string out="old";check(!ValueCodec::read_string(b,out,s.size())&&out=="old"&&b.position()==0);
            check(b.reset_output());
        }
        for(const auto& s:good16){
            const auto raw=wide(s,le);CdrSizeCalculator size(v);
            check(size.wstring(s.size())&&size.size()==raw.size());
            check(b.reset_output()&&ValueCodec::write_wstring(b,s,s.size())&&b.bytes()==raw);
            check(b.borrow_input(raw.data(),raw.size()));
            std::u16string out=u"old";check(ValueCodec::read_wstring(b,out,s.size())&&out==s&&b.remaining()==0);
            for(size_t len=0;len<raw.size();++len){
                check(b.borrow_input(raw.data(),len));out=u"old";
                check(!ValueCodec::read_wstring(b,out,s.size())&&out==u"old"&&b.position()==0);
            }
            check(b.reset_output());
        }
        for(const auto& s:bad16){
            const uint8_t prefix=7;
            check(b.reset_output()&&b.write_bytes(&prefix,1));
            const auto before=b.bytes();
            check(!ValueCodec::write_wstring(b,s,s.size())&&b.bytes()==before&&b.position()==1);
            const auto raw=wide(s,le);check(b.borrow_input(raw.data(),raw.size()));
            std::u16string out=u"old";check(!ValueCodec::read_wstring(b,out,s.size())&&out==u"old"&&b.position()==0);
            check(b.reset_output());
        }
        // Long strings exceed 64 KiB and exercise final multibyte/pair boundary.
        const std::string long8=std::string(131072,'a')+bytes({0xf0,0x90,0x80,0x80});
        const std::u16string long16=std::u16string(65536,u'A')+std::u16string{0xd800,0xdc00};
        auto raw8=narrow(long8,le);auto raw16=wide(long16,le);
        check(b.reset_output()&&ValueCodec::write_string(b,long8,long8.size())&&b.bytes()==raw8);
        check(b.borrow_input(raw8.data(),raw8.size()));
        std::string out8;check(ValueCodec::read_string(b,out8,long8.size())&&out8==long8);
        check(b.reset_output()&&ValueCodec::write_wstring(b,long16,long16.size())&&b.bytes()==raw16);
        check(b.borrow_input(raw16.data(),raw16.size()));
        std::u16string out16;check(ValueCodec::read_wstring(b,out16,long16.size())&&out16==long16);
        check(b.reset_output());
    }
}
