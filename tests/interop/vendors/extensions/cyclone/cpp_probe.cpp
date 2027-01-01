// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "../union_codec.h"
#if defined(APPEND_ONLY)
#include "AppendOnlyExtendedCpp.hpp"
#elif defined(EXT_UNION)
#include "ExtendedCpp.hpp"
#else
#include "MappingCpp.hpp"
#endif
#include <org/eclipse/cyclonedds/core/cdr/extended_cdr_v1_ser.hpp>
#include <org/eclipse/cyclonedds/core/cdr/extended_cdr_v2_ser.hpp>
using namespace interop;
using namespace org::eclipse::cyclonedds::core::cdr;

template<class Stream,class T,class Decode,class Verify>
void cross(const char* label,dc::CdrVersion v,dc::Endianness e,T& value,const std::vector<uint8_t>& ours,Decode decode_ours,Verify verify){
    const auto order=e==dc::Endianness::LITTLE?endianness::little_endian:endianness::big_endian;
    Stream measure(order);check(move(measure,value,key_mode::not_key),"Cyclone C++ measure");
    std::vector<uint8_t> vendor(measure.position(),0);
    Stream writer(order);writer.set_buffer(vendor.data(),vendor.size());
    check(write(writer,value,key_mode::not_key)&&writer.position()==vendor.size(),"Cyclone C++ write");

    if(std::string(label)=="MUTABLE1"){
        std::cout<<"MUTABLE1 vendor_size="<<vendor.size()<<" ours_size="<<ours.size()<<" vendor_prefix=";
        for(size_t i=0;i<vendor.size()&&i<64;++i)std::cout<<unsigned(vendor[i])<<",";
        std::cout<<" ours_prefix=";for(size_t i=0;i<ours.size()&&i<64;++i)std::cout<<unsigned(ours[i])<<",";
        std::cout<<std::endl;
    }
    decode_ours(vendor);auto input=ours;Stream reader(order);reader.set_buffer(input.data(),input.size());T out;
    check(read(reader,out,key_mode::not_key)&&reader.position()==input.size()&&verify(out),"Cyclone C++ read");
    std::cout<<"SERIALIZATION PASS Cyclone ISO C++ "<<label<<" XCDR"<<(v==dc::CdrVersion::XCDR1?1:2)<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" bytes="<<ours.size()<<" exact="<<(ours==vendor)<<std::endl;
}
template<class Stream,class T>void structure(const char* label,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const Sample& s){
    T value;value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
    cross<Stream>(label,v,e,value,extended_encode(v,e,ext,s),[&](const auto& w){extended_decode(v,e,ext,w,s,v==dc::CdrVersion::XCDR1&&ext==dc::Extensibility::MUTABLE?dc::Xcdr1MutableProfile::PADDED_LENGTH:dc::Xcdr1MutableProfile::STRICT);},[&](const T& out){return out.tag()==s.tag&&out.stamp()==s.stamp&&out.text()==s.text;});
}

#ifdef EXT_UNION
template<class T>void union_case(const char* mode,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const Choice& c){
    T value;if(c.disc==0)value.choice().number(c.number);else value.choice().text(c.text);
    cross<xcdr_v2_stream>(mode,v,e,value,ext_union_encode(v,e,ext,c),[&](const auto& w){ext_union_decode(v,e,ext,w,c);},[&](const T& out){const auto& x=out.choice();return x._d()==c.disc&&(c.disc==0?x.number()==c.number:x.text()==c.text);});
}
#endif
int main(int argc,char** argv){
    check(argc==2,"mode required");const std::string mode=argv[1];
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        auto s=sample(n);std::cout<<"TRY Cyclone ISO C++ "<<mode<<" n="<<n<<std::endl;
#ifdef EXT_UNION
        const auto v=dc::CdrVersion::XCDR2;
        for(int d:{0,1}){Choice c;c.disc=d;c.text=s.text;
            if(mode=="APPEND_UNION")union_case<CppAppendUnion>(mode.c_str(),v,e,dc::Extensibility::APPENDABLE,c);
#ifndef APPEND_ONLY
            else if(mode=="MUTABLE_UNION")union_case<CppMutableUnion>(mode.c_str(),v,e,dc::Extensibility::MUTABLE,c);
#endif
            else check(false,"union mode");
        }
#else
        const auto v=dc::CdrVersion::XCDR1;
        if(mode=="MUTABLE1")structure<xcdr_v1_stream,MappingCppMutable>(mode.c_str(),v,e,dc::Extensibility::MUTABLE,s);
        else if(mode=="OPTIONAL1")for(bool present:{false,true}){
            OptionalSample o;o.present=present;o.text=s.text;MappingCppOptional value;value.tag(o.tag);value.text(o.text);if(present)value.opt()=o.opt;
            cross<xcdr_v1_stream>(mode.c_str(),v,e,value,optional_encode(v,e,o),[&](const auto& w){optional_decode(v,e,w,o);},[&](const MappingCppOptional& out){return out.tag()==o.tag&&out.text()==o.text&&bool(out.opt())==present&&(!present||*out.opt()==o.opt);});
        }else check(false,"legacy mode");
#endif
    }
}
