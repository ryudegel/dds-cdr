// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#if __has_include("AdvancedPubSubTypes.hpp")
#include "AdvancedPubSubTypes.hpp"
#else
#include "AdvancedPubSubTypes.h"
#endif
#include <cstring>
using namespace interop;
using eprosima::fastdds::rtps::SerializedPayload_t;
using eprosima::fastdds::dds::DataRepresentationId_t;
constexpr auto v=dc::CdrVersion::XCDR2;
template<class Pub,class T,class Encode,class Decode,class Equal>
void cross(const char* kind,size_t n,T& value,dc::Encoding enc,Encode encode_body,Decode decode_body,Equal equal_value){
    Pub pub; T out;
    SerializedPayload_t vendor(512u*1024u);
    check(pub.serialize(&value,vendor,DataRepresentationId_t::XCDR2_DATA_REPRESENTATION)&&vendor.length>=4,"Fast DDS 3 serialize");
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
template<class Pub,class T>
void structure(const char* name,const Sample& s,dc::Extensibility ext,dc::Encoding enc){
    T value;value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
    cross<Pub>(name,s.text.size(),value,enc,[&](auto e){return extended_encode(v,e,ext,s);},
        [&](auto e,const auto& w){extended_decode(v,e,ext,w,s);},
        [&](const T& o){return o.tag()==s.tag&&o.stamp()==s.stamp&&o.text()==s.text;});
}
int main(){
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        auto s=sample(n);
        structure<F3FinalPubSubType,F3Final>("FINAL",s,dc::Extensibility::FINAL,dc::Encoding::PLAIN);
        structure<F3AppendPubSubType,F3Append>("APPENDABLE",s,dc::Extensibility::APPENDABLE,dc::Encoding::DELIMITED);
        structure<F3MutablePubSubType,F3Mutable>("MUTABLE",s,dc::Extensibility::MUTABLE,dc::Encoding::PARAMETER_LIST);
        for(bool present:{false,true}){
            OptionalSample x;x.present=present;x.text=s.text;
            F3Optional value;value.tag(x.tag);value.text(x.text);if(present)value.opt(x.opt);
            cross<F3OptionalPubSubType>("OPTIONAL",n,value,dc::Encoding::PLAIN,
                [&](auto e){return optional_encode(v,e,x);},
                [&](auto e,const auto& w){optional_decode(v,e,w,x);},
                [&](const F3Optional& o){return o.tag()==x.tag&&o.text()==x.text&&o.opt().has_value()==present&&(!present||o.opt().value()==x.opt);});
        }
        for(int d:{0,1}){
            Choice x;x.disc=d;x.text=s.text;F3UnionTopic value;if(d==0)value.choice().number(x.number);else value.choice().text(x.text);
            cross<F3UnionTopicPubSubType>("UNION",n,value,dc::Encoding::PLAIN,
                [&](auto e){return choice_encode(v,e,x);},
                [&](auto e,const auto& w){choice_decode(v,e,w,x);},
                [&](const F3UnionTopic& o){return o.choice()._d()==d&&(d==0?o.choice().number()==x.number:o.choice().text()==x.text);});
        }
    }
}
