// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "MappingCpp.hpp"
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
    decode_ours(vendor);auto input=ours;Stream reader(order);reader.set_buffer(input.data(),input.size());T out;
    check(read(reader,out,key_mode::not_key)&&reader.position()==input.size()&&verify(out),"Cyclone C++ read");
    std::cout<<"SERIALIZATION PASS Cyclone ISO C++ "<<label<<" XCDR"<<(v==dc::CdrVersion::XCDR1?1:2)<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" bytes="<<ours.size()<<" exact="<<(ours==vendor)<<std::endl;
}
template<class Stream,class T>void structure(const char* label,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const Sample& s){
    T value;value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
    cross<Stream>(label,v,e,value,extended_encode(v,e,ext,s),[&](const auto& w){extended_decode(v,e,ext,w,s);},[&](const T& out){return out.tag()==s.tag&&out.stamp()==s.stamp&&out.text()==s.text;});
}
template<class Stream>void cases(dc::CdrVersion v,dc::Endianness e,const Sample& s){
    structure<Stream,MappingCpp>("FINAL",v,e,dc::Extensibility::FINAL,s);
    structure<Stream,MappingCppAppend>("APPENDABLE",v,e,dc::Extensibility::APPENDABLE,s);
    if(v==dc::CdrVersion::XCDR2)structure<Stream,MappingCppMutable>("MUTABLE",v,e,dc::Extensibility::MUTABLE,s);
    for(int d:{0,1}){
        Choice c;c.disc=d;c.text=s.text;MappingCppUnion value;
        if(d==0)value.choice().number(c.number);else value.choice().text(c.text);
        cross<Stream>("UNION",v,e,value,choice_encode(v,e,c),[&](const auto& w){choice_decode(v,e,w,c);},[&](const MappingCppUnion& out){const auto& x=out.choice();return x._d()==d&&(d==0?x.number()==c.number:x.text()==c.text);});
    }
    if(v==dc::CdrVersion::XCDR2)for(bool present:{false,true}){
        OptionalSample o;o.present=present;o.text=s.text;MappingCppOptional value;value.tag(o.tag);value.text(o.text);
        if(present)value.opt()=o.opt;
        cross<Stream>("OPTIONAL",v,e,value,optional_encode(v,e,o),[&](const auto& w){optional_decode(v,e,w,o);},[&](const MappingCppOptional& out){return out.tag()==o.tag&&out.text()==o.text&&bool(out.opt())==present&&(!present||*out.opt()==o.opt);});
    }
}
int main(){
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        const auto s=sample(n);cases<xcdr_v1_stream>(dc::CdrVersion::XCDR1,e,s);cases<xcdr_v2_stream>(dc::CdrVersion::XCDR2,e,s);
    }
}
