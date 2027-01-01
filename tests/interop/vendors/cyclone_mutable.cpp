// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "sample.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <fstream>
#include <iterator>
#include <cstring>
using namespace interop;
namespace {
struct Members {
    uint8_t a=0x51;
    uint16_t b=0x1234;
    uint32_t c=0x12345678;
    uint64_t d=0x0123456789abcdefULL;
    std::string text;
    std::vector<uint32_t> words;
    std::vector<uint64_t> longs;
    std::vector<uint8_t> decoded_words,decoded_longs;
};
template<class T>bool put_scalar(dc::CdrBuffer& b,void* p){return b.write_scalar(p,sizeof(T));}
template<class T>bool get_scalar(dc::CdrBuffer& b,void* p){return b.read_scalar(p,sizeof(T));}
bool put_text(dc::CdrBuffer& b,void* p){auto& s=*static_cast<Members*>(p);return dc::ValueCodec::write_string(b,s.text,262144);}
bool put_words(dc::CdrBuffer& b,void* p){auto& s=*static_cast<Members*>(p);return dc::ValueCodec::write_primitive_sequence(b,s.words.data(),s.words.size(),4,65536);}
bool put_longs(dc::CdrBuffer& b,void* p){auto& s=*static_cast<Members*>(p);return dc::ValueCodec::write_primitive_sequence(b,s.longs.data(),s.longs.size(),8,65536);}
bool write_members(dc::CdrBuffer& b,void* p){
    auto& s=*static_cast<Members*>(p);
    using A=dc::AggregateCodec;
    return A::write_mutable_member_compact(b,0,false,1,put_scalar<uint8_t>,&s.a)
        &&A::write_mutable_member_compact(b,1,false,2,put_scalar<uint16_t>,&s.b)
        &&A::write_mutable_member_compact(b,2,false,4,put_scalar<uint32_t>,&s.c)
        &&A::write_mutable_member_compact(b,3,false,8,put_scalar<uint64_t>,&s.d)
        &&A::write_mutable_member_sized(b,4,false,put_text,p)
        &&A::write_mutable_member_reused_length(b,5,false,5,put_text,p)
        &&A::write_mutable_member_reused_length(b,6,false,6,put_words,p)
        &&A::write_mutable_member_reused_length(b,7,false,7,put_longs,p);
}
dc::MemberResult read_member(dc::CdrBuffer& b,uint32_t id,void* p){
    auto& s=*static_cast<Members*>(p);
    bool ok=false;
    switch(id){
    case 0:ok=get_scalar<uint8_t>(b,&s.a);break;
    case 1:ok=get_scalar<uint16_t>(b,&s.b);break;
    case 2:ok=get_scalar<uint32_t>(b,&s.c);break;
    case 3:ok=get_scalar<uint64_t>(b,&s.d);break;
    case 4:{std::string text;ok=dc::ValueCodec::read_string(b,text,262144)&&text==s.text;break;}
    case 5:{std::string text;ok=dc::ValueCodec::read_string(b,text,262144)&&text==s.text;break;}
    case 6:ok=dc::ValueCodec::read_primitive_sequence(b,s.decoded_words,4,65536);break;
    case 7:ok=dc::ValueCodec::read_primitive_sequence(b,s.decoded_longs,8,65536);break;
    default:return dc::MemberResult::UNKNOWN;
    }
    return ok?dc::MemberResult::HANDLED:dc::MemberResult::ERROR;
}
void decode_members(dc::Endianness e,const std::vector<uint8_t>& wire,const Members& expected){
    dc::CdrBuffer b(dc::CdrVersion::XCDR2,e);
    check(b.borrow_input(wire.data(),wire.size()),"bind");
    dc::Encapsulation header;
    check(dc::read_encapsulation(b,dc::WireContext::RTPS,header)&&header.version==dc::CdrVersion::XCDR2&&header.endian==e&&header.encoding==dc::Encoding::PARAMETER_LIST,"mutable header");
    Members actual;actual.text=expected.text;actual.a=0;actual.b=0;actual.c=0;actual.d=0;
    const uint32_t required[]={0,1,2,3,4,5,6,7};
    check(dc::AggregateCodec::read_mutable(b,read_member,&actual,required,8)&&b.remaining()==0,"mutable decode");
    check(actual.a==expected.a&&actual.b==expected.b&&actual.c==expected.c&&actual.d==expected.d,"fixed members");
    check(actual.decoded_words.size()==expected.words.size()*4&&actual.decoded_longs.size()==expected.longs.size()*8,"sequence size");
    if(!expected.words.empty())check(std::memcmp(actual.decoded_words.data(),expected.words.data(),actual.decoded_words.size())==0,"sequence32");
    if(!expected.longs.empty())check(std::memcmp(actual.decoded_longs.data(),expected.longs.data(),actual.decoded_longs.size())==0,"sequence64");
}
}
int main(int argc,char** argv){
    check(argc==5,"args: endian size input output");
    const auto e=std::string(argv[1])=="LE"?dc::Endianness::LITTLE:dc::Endianness::BIG;
    const auto n=std::stoul(argv[2]);
    Members s;s.text=sample(n).text;s.words.resize(n/4);s.longs.resize(n/8);
    for(size_t j=0;j<s.words.size();++j)s.words[j]=static_cast<uint32_t>(j*17+3);
    for(size_t j=0;j<s.longs.size();++j)s.longs[j]=0x0123456789abcdefULL+j;
    std::ifstream input(argv[3],std::ios::binary);check(bool(input),"input open");
    const std::vector<uint8_t> wire((std::istreambuf_iterator<char>(input)),{});
    decode_members(e,wire,s);
    dc::CdrBuffer b(dc::CdrVersion::XCDR2,e);
    check(dc::write_encapsulation(b,dc::Encoding::PARAMETER_LIST,dc::WireContext::RTPS)&&dc::AggregateCodec::write(b,dc::Extensibility::MUTABLE,write_members,&s),"mutable write");
    decode_members(e,b.bytes(),s);
    // Independently inspect all eight emitted length codes.
    dc::CdrBuffer probe(dc::CdrVersion::XCDR2,e);dc::Encapsulation header;
    check(probe.borrow_input(b.bytes().data(),b.bytes().size())&&dc::read_encapsulation(probe,dc::WireContext::RTPS,header),"inspect");
    size_t end=0;check(dc::Xcdr2Codec::read_delimited(probe,end),"DHEADER");
    for(uint8_t lc=0;lc<8;++lc){dc::MemberHeader h;check(dc::Xcdr2Codec::read_member_header(probe,h)&&h.id==lc&&h.length_code==lc&&probe.seek(h.end),"LC0..7");}
    check(probe.position()==end&&probe.remaining()==0,"exact LC scan");
    std::ofstream output(argv[4],std::ios::binary);output.write(reinterpret_cast<const char*>(b.bytes().data()),static_cast<std::streamsize>(b.bytes().size()));check(bool(output),"output");
}
