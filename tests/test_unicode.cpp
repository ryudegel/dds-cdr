// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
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
        CdrBuffer b(v,e);check(b.set_string_validation(StringValidation::Strict));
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
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e), other(v,e);
        check(b.string_validation()==StringValidation::Basic);
        check(other.set_string_validation(StringValidation::Strict));
        check(!b.set_string_validation(static_cast<StringValidation>(255)));
        { CdrBuffer::WriteTransaction tx(b); check(!b.set_string_validation(StringValidation::Strict)); }
        { CdrBuffer::ReadTransaction tx(b); check(!b.set_string_validation(StringValidation::Strict)); }
        for(const auto& s:bad8){
            const bool ok=s.find('\0')==std::string::npos;
            check(b.reset_output()&&ValueCodec::write_string(b,s,s.size())==ok);
            const auto raw=narrow(s,e==Endianness::LITTLE);
            for(bool reuse:{false,true}){
                std::string out="old";if(reuse)out.reserve(1024);
                check(b.borrow_input(raw.data(),raw.size()));
                check(ValueCodec::read_string(b,out,s.size())==ok);
                check(ok?out==s:out=="old"&&b.position()==0);
            }
        }
        for(const auto& s:bad16){
            const bool ok=s.front()!=0xfeff&&s.front()!=0xfffe&&s.back()!=0;
            check(b.reset_output()&&ValueCodec::write_wstring(b,s,s.size())==ok);
            const auto raw=wide(s,e==Endianness::LITTLE);
            for(bool reuse:{false,true}){
                std::u16string out=u"old";if(reuse)out.reserve(1024);
                check(b.borrow_input(raw.data(),raw.size()));
                check(ValueCodec::read_wstring(b,out,s.size())==ok);
                check(ok?out==s:out==u"old"&&b.position()==0);
            }
        }
        check(b.reset_output()&&b.set_string_validation(StringValidation::Strict));
        check(b.reset_output()&&b.string_validation()==StringValidation::Strict);
        check(!ValueCodec::write_string(b,bytes({0xff}),1));
        check(other.string_validation()==StringValidation::Strict);
    }
    // REV-09: raw octets are an explicit legacy-only path, not a weakening
    // of the standard UTF-8 API. Budget and termination rules remain.
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        const bool legacy=version==CdrVersion::XCDR1,le=endian==Endianness::LITTLE;
        CdrBuffer buffer(version,endian);check(buffer.set_string_validation(StringValidation::Strict));
        // E9 B0 A1 is valid UTF-8 (U+9C21); use an invalid continuation.
        const std::string octets=bytes({0xe9,0xb0,0x41});
        const auto raw=narrow(octets,le);
        check(!ValueCodec::write_string(buffer,octets,octets.size())&&buffer.bytes().empty());
        check(ValueCodec::write_raw_string(buffer,octets,octets.size())==legacy);
        if(legacy)check(buffer.bytes()==raw);
        check(buffer.borrow_input(raw.data(),raw.size()));
        std::string out="old";out.reserve(1024);
        check(!ValueCodec::read_string(buffer,out,octets.size())&&out=="old"&&buffer.position()==0);
        check(ValueCodec::read_raw_string(buffer,out,octets.size())==legacy);
        if(legacy)check(out==octets&&buffer.remaining()==0&&out.capacity()>=1024);
        else check(out=="old"&&buffer.position()==0);
        check(buffer.borrow_input(raw.data(),raw.size())&&buffer.configure_decode_budgets(0,octets.size(),16));
        out="old";check(!ValueCodec::read_raw_string(buffer,out,octets.size())&&out=="old"&&buffer.position()==0);
        const auto embedded=narrow(bytes({0xe9,0,0x41}),le);
        check(buffer.borrow_input(embedded.data(),embedded.size())&&buffer.configure_decode_budgets(0,64,16));
        check(!ValueCodec::read_raw_string(buffer,out,3)&&out=="old"&&buffer.position()==0);
        check(buffer.reset_output());
        check(!ValueCodec::write_raw_string(buffer,bytes({0xe9,0,0x41}),3)&&buffer.bytes().empty());
        // Reused narrow storage, including invalid and truncated input.
        const std::string large(131073,'A');
        const auto good=narrow(large,le);
        out.reserve(large.size()+64);
        const auto capacity=out.capacity();
        const auto* ptr=out.data();
        check(buffer.configure_decode_budgets(0,good.size(),16)&&buffer.borrow_input(good.data(),good.size()));
        check(ValueCodec::read_string(buffer,out,large.size())&&out==large&&out.capacity()==capacity&&out.data()==ptr);
        check(buffer.borrow_input(good.data(),good.size()-1));
        check(!ValueCodec::read_string(buffer,out,large.size())&&out==large&&buffer.position()==0&&out.data()==ptr);
        check(buffer.reset_output());
        // Reused wide string: independent wire, surrogate boundary, invalid
        // input, byte budget, and output identity after rejection.
        const std::u16string large_wide=std::u16string(65537,u'A')+std::u16string{0xd800,0xdc00};
        auto valid=wide(large_wide,le);
        std::u16string wide_out=u"old";wide_out.reserve(large_wide.size()+64);
        const auto wide_capacity=wide_out.capacity();
        const auto* wide_ptr=wide_out.data();
        check(buffer.configure_decode_budgets(0,valid.size(),16)&&buffer.borrow_input(valid.data(),valid.size()));
        check(ValueCodec::read_wstring(buffer,wide_out,large_wide.size())&&wide_out==large_wide&&wide_out.capacity()==wide_capacity&&wide_out.data()==wide_ptr);
        auto invalid=valid;
        invalid.at(invalid.size()-2)=le?0:0xd8;invalid.at(invalid.size()-1)=le?0xd8:0;
        check(buffer.borrow_input(invalid.data(),invalid.size()));
        check(!ValueCodec::read_wstring(buffer,wide_out,large_wide.size())&&wide_out==large_wide&&buffer.position()==0&&wide_out.data()==wide_ptr);
        check(buffer.borrow_input(valid.data(),valid.size()-1));
        check(!ValueCodec::read_wstring(buffer,wide_out,large_wide.size())&&wide_out==large_wide&&buffer.position()==0);
        check(buffer.borrow_input(valid.data(),valid.size())&&buffer.configure_decode_budgets(0,large_wide.size()*2-1,16));
        check(!ValueCodec::read_wstring(buffer,wide_out,large_wide.size())&&wide_out==large_wide&&buffer.position()==0);
        check(buffer.reset_output());
    }

}
