// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "../union_codec.h"
#ifdef EXT_UNION
#include "ExtendedUnionPubSubTypes.hpp"
#else
#include "AdvancedPubSubTypes.hpp"
#endif
#include <cstring>
using namespace interop;
using eprosima::fastdds::rtps::SerializedPayload_t;
using eprosima::fastdds::dds::DataRepresentationId_t;

template<class Pub,class T,class Encode,class Decode,class Equal>
void cross(const char* kind,size_t n,dc::CdrVersion v,T& value,dc::Encoding enc,Encode encode_body,Decode decode_body,Equal equal_value){
    Pub pub; T out;
    SerializedPayload_t vendor(512u*1024u);
    check(pub.serialize(&value,vendor,v==dc::CdrVersion::XCDR1?DataRepresentationId_t::XCDR_DATA_REPRESENTATION:DataRepresentationId_t::XCDR2_DATA_REPRESENTATION)&&vendor.length>=4,"Fast DDS 3 serialize");
    const std::vector<uint8_t> wire(vendor.data,vendor.data+vendor.length);
    const auto e=(wire[1]&1)?dc::Endianness::LITTLE:dc::Endianness::BIG;
    dc::CdrBuffer h(v,e);
    check(dc::write_encapsulation(h,enc,dc::WireContext::RTPS),"header");
    auto ours=h.bytes();
    check(ours[0]==wire[0]&&ours[1]==wire[1],"representation id");
    // Direct TopicDataType calls are not RTPS packets. Compare the logical body,
    // without interpreting transport padding flags as physically present bytes.
    const std::vector<uint8_t> body(wire.begin()+4,wire.end());
    decode_body(e,body);
    const auto raw=encode_body(e); ours.insert(ours.end(),raw.begin(),raw.end());
    SerializedPayload_t input(static_cast<uint32_t>(ours.size()));
    std::memcpy(input.data,ours.data(),ours.size());input.length=static_cast<uint32_t>(ours.size());input.encapsulation=vendor.encapsulation;
    check(pub.deserialize(input,&out)&&equal_value(out),"Fast DDS 3 generated decode");
    std::cout<<"SERIALIZATION PASS Fast DDS 3 "<<kind<<" n="<<n<<" body_exact="<<(raw==body)<<" wire_exact="<<(ours==wire)<<std::endl;
}

#ifdef EXT_UNION
template<class Pub,class T>void union_case(const char* mode,size_t n,dc::Extensibility ext,const Choice& x){
    constexpr auto v=dc::CdrVersion::XCDR2;
    T value;if(x.disc==0)value.choice().number(x.number);else value.choice().text(x.text);
    // The enclosing struct is FINAL even when its union member is extensible.
    cross<Pub>(mode,n,v,value,dc::Encoding::PLAIN,
        [&](auto e){return ext_union_encode(v,e,ext,x);},
        [&](auto e,const auto& w){ext_union_decode(v,e,ext,w,x);},
        [&](const T& o){return o.choice()._d()==x.disc&&(x.disc==0?o.choice().number()==x.number:o.choice().text()==x.text);});
}
#else
template<class Pub,class T>void structure(const char* mode,const Sample& s,dc::Extensibility ext,dc::Encoding enc){
    constexpr auto v=dc::CdrVersion::XCDR1;
    T value;value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
    cross<Pub>(mode,s.text.size(),v,value,enc,
        [&](auto e){return extended_encode(v,e,ext,s);},
        [&](auto e,const auto& w){extended_decode(v,e,ext,w,s);},
        [&](const T& o){return o.tag()==s.tag&&o.stamp()==s.stamp&&o.text()==s.text;});
}
#endif
int main(int argc,char** argv){
    check(argc==2,"mode");const std::string mode=argv[1];
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        const auto s=sample(n);std::cout<<"TRY Fast DDS 3 "<<mode<<" n="<<n<<std::endl;
#ifdef EXT_UNION
        for(int d:{0,1}){Choice x;x.disc=d;x.text=s.text;
            if(mode=="APPEND_UNION")union_case<FAppendUnionPubSubType,FAppendUnion>(mode.c_str(),n,dc::Extensibility::APPENDABLE,x);
            else if(mode=="MUTABLE_UNION")union_case<FMutableUnionPubSubType,FMutableUnion>(mode.c_str(),n,dc::Extensibility::MUTABLE,x);
            else check(false,"union mode");
        }
#else
        constexpr auto v=dc::CdrVersion::XCDR1;
        if(mode=="APPENDABLE1")structure<F3AppendPubSubType,F3Append>(mode.c_str(),s,dc::Extensibility::APPENDABLE,dc::Encoding::PLAIN);
        else if(mode=="MUTABLE1")structure<F3MutablePubSubType,F3Mutable>(mode.c_str(),s,dc::Extensibility::MUTABLE,dc::Encoding::PARAMETER_LIST);
        else if(mode=="OPTIONAL1")for(bool present:{false,true}){
            OptionalSample x;x.present=present;x.text=s.text;
            F3Optional value;value.tag(x.tag);value.text(x.text);if(present)value.opt(x.opt);
            cross<F3OptionalPubSubType>(mode.c_str(),n,v,value,dc::Encoding::PLAIN,
                [&](auto e){return optional_encode(v,e,x);},
                [&](auto e,const auto& w){optional_decode(v,e,w,x);},
                [&](const F3Optional& o){return o.tag()==x.tag&&o.text()==x.text&&o.opt().has_value()==present&&(!present||o.opt().value()==x.opt);});
        }else check(false,"legacy mode");
#endif
    }
}
