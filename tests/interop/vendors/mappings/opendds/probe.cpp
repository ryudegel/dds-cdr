// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "MappingTypeSupportImpl.h"
#include <dds/DCPS/Serializer.h>
#include <ace/Message_Block.h>
#include <cstring>
using namespace interop;
namespace od=OpenDDS::DCPS;
#ifdef OPTIONAL_PROBE
#include "OptionalTypeSupportImpl.h"
#endif

template<class T,class Verify,class Decode>
void cross(const char* label,dc::CdrVersion v,dc::Endianness e,T& value,const std::vector<uint8_t>& ours,Decode decode_ours,Verify verify){
    const od::Encoding enc(v==dc::CdrVersion::XCDR1?od::Encoding::KIND_XCDR1:od::Encoding::KIND_XCDR2,e==dc::Endianness::LITTLE?od::ENDIAN_LITTLE:od::ENDIAN_BIG);
    ACE_Message_Block mb(512u*1024u);std::memset(mb.wr_ptr(),0,mb.space());
    od::Serializer writer(&mb,enc);check(writer<<value,"OpenDDS generated write");
    const auto* p=reinterpret_cast<const uint8_t*>(mb.rd_ptr());
    const std::vector<uint8_t> vendor(p,p+mb.length());decode_ours(vendor);
    ACE_Message_Block input(ours.size());check(input.copy(reinterpret_cast<const char*>(ours.data()),ours.size())==0,"bind");
    od::Serializer reader(&input,enc);T out;
    check(reader>>out,"OpenDDS generated read");check(verify(out)&&input.length()==0,"OpenDDS generated equality/consumption");
    std::cout<<"SERIALIZATION PASS OpenDDS "<<label<<" XCDR"<<(v==dc::CdrVersion::XCDR1?1:2)<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" bytes="<<ours.size()<<" exact="<<(ours==vendor)<<std::endl;
}
template<class T>void structure(const char* label,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const Sample& s){
    T value;
#ifdef MODERN_MAPPING
    value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
    auto verify=[&](const T& out){return out.tag()==s.tag&&out.stamp()==s.stamp&&out.text()==s.text;};
#else
    value.tag=s.tag;value.stamp=s.stamp;value.text=s.text.c_str();
    auto verify=[&](const T& out){return out.tag==s.tag&&out.stamp==s.stamp&&s.text==out.text.in();};
#endif
    cross(label,v,e,value,extended_encode(v,e,ext,s),[&](const auto& wire){extended_decode(v,e,ext,wire,s);},verify);
}
void union_case(dc::CdrVersion v,dc::Endianness e,const Choice& s){
    MappingUnion value;
#ifdef MODERN_MAPPING
    auto& choice=value.choice();
#else
    auto& choice=value.choice;
#endif
    if(s.disc==0)choice.number(s.number);
    else{
#ifdef MODERN_MAPPING
        choice.text(s.text);
#else
        choice.text(s.text.c_str());
#endif
    }
    cross("UNION",v,e,value,choice_encode(v,e,s),[&](const auto& wire){choice_decode(v,e,wire,s);},[&](const MappingUnion& out){
#ifdef MODERN_MAPPING
        const auto& c=out.choice();
#else
        const auto& c=out.choice;
#endif
        return c._d()==s.disc&&(s.disc==0?c.number()==s.number:s.text==c.text());
    });
}
#ifdef OPTIONAL_PROBE
void optional_case(dc::Endianness e,const OptionalSample& s){
    const auto v=dc::CdrVersion::XCDR2;MappingOptional value;value.tag(s.tag);value.text(s.text);
    if(s.present)value.opt()=s.opt;
    cross("OPTIONAL",v,e,value,optional_encode(v,e,s),[&](const auto& wire){optional_decode(v,e,wire,s);},[&](const MappingOptional& out){return out.tag()==s.tag&&out.text()==s.text&&bool(out.opt())==s.present&&(!s.present||*out.opt()==s.opt);});
}
#endif
int main(){
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        const auto s=sample(n);const auto v2=dc::CdrVersion::XCDR2;
        for(auto v:{dc::CdrVersion::XCDR1,v2}){
            structure<MappingSample>("FINAL",v,e,dc::Extensibility::FINAL,s);
            for(int d:{0,1}){Choice c;c.disc=d;c.text=s.text;union_case(v,e,c);}
        }
        structure<MappingAppend>("APPENDABLE",v2,e,dc::Extensibility::APPENDABLE,s);
        structure<MappingMutable>("MUTABLE",v2,e,dc::Extensibility::MUTABLE,s);
#ifdef OPTIONAL_PROBE
        for(bool present:{false,true}){OptionalSample o;o.present=present;o.text=s.text;optional_case(e,o);}
#endif
    }
}
