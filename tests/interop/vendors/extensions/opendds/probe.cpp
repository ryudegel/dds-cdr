// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "../union_codec.h"
#ifdef EXT_UNION
#include "ExtendedUnionTypeSupportImpl.h"
#else
#include "MappingTypeSupportImpl.h"
#endif
#include <dds/DCPS/Serializer.h>
#include <ace/Message_Block.h>
#include <cstring>
using namespace interop;
namespace od=OpenDDS::DCPS;


template<class T,class Verify,class Decode>
void cross(const char* label,dc::CdrVersion v,dc::Endianness e,T& value,const std::vector<uint8_t>& ours,Decode decode_ours,Verify verify){
    const od::Encoding enc(v==dc::CdrVersion::XCDR1?od::Encoding::KIND_XCDR1:od::Encoding::KIND_XCDR2,e==dc::Endianness::LITTLE?od::ENDIAN_LITTLE:od::ENDIAN_BIG);
    ACE_Message_Block mb(512u*1024u);std::memset(mb.wr_ptr(),0,mb.space());
    od::Serializer writer(&mb,enc);check(writer<<value,"OpenDDS generated write");
    const auto* p=reinterpret_cast<const uint8_t*>(mb.rd_ptr());
    const std::vector<uint8_t> vendor(p,p+mb.length());
    if(std::string(label)=="MUTABLE1"){
        std::cout<<"MUTABLE1 vendor_size="<<vendor.size()<<" ours_size="<<ours.size()<<" vendor_prefix=";
        for(size_t i=0;i<vendor.size()&&i<64;++i)std::cout<<unsigned(vendor[i])<<",";
        std::cout<<" ours_prefix=";for(size_t i=0;i<ours.size()&&i<64;++i)std::cout<<unsigned(ours[i])<<",";
        std::cout<<std::endl;
    }
    decode_ours(vendor);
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
    cross(label,v,e,value,extended_encode(v,e,ext,s),[&](const auto& wire){extended_decode(v,e,ext,wire,s,v==dc::CdrVersion::XCDR1&&ext==dc::Extensibility::MUTABLE?dc::Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE:dc::Xcdr1MutableProfile::STRICT);},verify);
}

#ifdef EXT_UNION
template<class T>void union_case(const char* label,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const Choice& s){
    T value;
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
    cross(label,v,e,value,ext_union_encode(v,e,ext,s),[&](const auto& wire){ext_union_decode(v,e,ext,wire,s);},[&](const T& out){
#ifdef MODERN_MAPPING
        const auto& c=out.choice();
#else
        const auto& c=out.choice;
#endif
        return c._d()==s.disc&&(s.disc==0?c.number()==s.number:s.text==c.text());
    });
}
#endif
int main(int argc,char** argv){
    check(argc==2,"mode required");const std::string mode=argv[1];
    const auto v=(mode=="APPENDABLE1"||mode=="MUTABLE1")?dc::CdrVersion::XCDR1:dc::CdrVersion::XCDR2;
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        const auto s=sample(n);
        std::cout<<"TRY OpenDDS "<<mode<<" n="<<n<<std::endl;
#ifdef EXT_UNION
        for(int d:{0,1}){Choice c;c.disc=d;c.text=s.text;
            if(mode=="APPEND_UNION")union_case<OAppendUnion>(mode.c_str(),v,e,dc::Extensibility::APPENDABLE,c);
            else if(mode=="MUTABLE_UNION")union_case<OMutableUnion>(mode.c_str(),v,e,dc::Extensibility::MUTABLE,c);
            else check(false,"union mode");
        }
#else
        if(mode=="APPENDABLE1")structure<MappingAppend>(mode.c_str(),v,e,dc::Extensibility::APPENDABLE,s);
        else if(mode=="MUTABLE1")structure<MappingMutable>(mode.c_str(),v,e,dc::Extensibility::MUTABLE,s);
        else check(false,"legacy mode");
#endif
    }
}
