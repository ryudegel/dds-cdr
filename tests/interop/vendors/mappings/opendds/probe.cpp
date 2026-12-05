#include "sample.h"
#include "MappingTypeSupportImpl.h"
#include <dds/DCPS/Serializer.h>
#include <ace/Message_Block.h>
#include <cstring>
using namespace interop;
namespace od=OpenDDS::DCPS;
int main(){
#ifdef MODERN_MAPPING
    const char* mapping="C++11";
#else
    const char* mapping="Classic";
#endif
    for(auto v:{dc::CdrVersion::XCDR1,dc::CdrVersion::XCDR2})
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65537),size_t(131073)}){
        const auto s=sample(n);
        MappingSample value;
#ifdef MODERN_MAPPING
        value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
#else
        value.tag=s.tag;value.stamp=s.stamp;value.text=s.text.c_str();
#endif
        const od::Encoding enc(v==dc::CdrVersion::XCDR1?od::Encoding::KIND_XCDR1:od::Encoding::KIND_XCDR2,e==dc::Endianness::LITTLE?od::ENDIAN_LITTLE:od::ENDIAN_BIG);
        ACE_Message_Block mb(512u*1024u);std::memset(mb.wr_ptr(),0,mb.space());
        od::Serializer writer(&mb,enc);
        check(writer<<value,"generated OpenDDS write");
        const auto* p=reinterpret_cast<const uint8_t*>(mb.rd_ptr());
        const std::vector<uint8_t> vendor(p,p+mb.length());
        decode(v,e,dc::Extensibility::FINAL,vendor,s,false);
        const auto ours=encode(v,e,dc::Extensibility::FINAL,s,false);
        ACE_Message_Block input(ours.size());check(input.copy(reinterpret_cast<const char*>(ours.data()),ours.size())==0,"bind");
        od::Serializer reader(&input,enc);MappingSample out;
        check(reader>>out,"generated OpenDDS read");
#ifdef MODERN_MAPPING
        check(out.tag()==s.tag&&out.stamp()==s.stamp&&out.text()==s.text,"value equality");
#else
        check(out.tag==s.tag&&out.stamp==s.stamp&&s.text==out.text.in(),"value equality");
#endif
        check(input.length()==0,"exact consumption");
        std::cout<<"OpenDDS "<<mapping<<" XCDR"<<(v==dc::CdrVersion::XCDR1?1:2)<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" n="<<n<<" exact="<<(ours==vendor)<<std::endl;
    }
    std::cout<<"20 generated "<<mapping<<" cases passed"<<std::endl;
}
