// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "MappingPubSubTypes.h"
#include <cstring>
using namespace interop;
using eprosima::fastrtps::rtps::SerializedPayload_t;
int main(){
    MappingSamplePubSubType pub;
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65537),size_t(131073)}){
        const auto s=sample(n);MappingSample value,out;
        value.tag(s.tag);value.stamp(s.stamp);value.text(s.text);
        SerializedPayload_t vendor(512u*1024u);
        check(pub.serialize(&value,&vendor)&&vendor.length>=4,"generated Fast DDS serialize");
        const std::vector<uint8_t> wire(vendor.data,vendor.data+vendor.length);
        const auto e=wire[1]==1?dc::Endianness::LITTLE:dc::Endianness::BIG;
        decode(dc::CdrVersion::XCDR1,e,dc::Extensibility::FINAL,wire,s,true);
        const auto ours=encode(dc::CdrVersion::XCDR1,e,dc::Extensibility::FINAL,s,true);
        SerializedPayload_t input(static_cast<uint32_t>(ours.size()));std::memcpy(input.data,ours.data(),ours.size());input.length=static_cast<uint32_t>(ours.size());input.encapsulation=vendor.encapsulation;
        check(pub.deserialize(&input,&out)&&out.tag()==s.tag&&out.stamp()==s.stamp&&out.text()==s.text,"generated Fast DDS decode");
        std::cout<<"Fast DDS generated C++11 XCDR1 n="<<n<<" exact="<<(ours==wire)<<std::endl;
    }
    
    std::cout<<"5 generated Fast DDS C++11 cases passed"<<std::endl;
    MappingUnionPubSubType union_pub;
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)})
    for(int d:{0,1}){
        Choice s;s.disc=d;s.text=sample(n).text;MappingUnion value,out;
        if(d==0)value.choice().number(s.number);else value.choice().text(s.text);
        SerializedPayload_t vendor(512u*1024u);check(union_pub.serialize(&value,&vendor)&&vendor.length>=4,"Fast DDS union serialize");
        const std::vector<uint8_t> wire(vendor.data,vendor.data+vendor.length);
        const auto e=wire[1]==1?dc::Endianness::LITTLE:dc::Endianness::BIG;
        const auto v=dc::CdrVersion::XCDR1;
        choice_decode(v,e,wire,s,true);const auto ours=choice_encode(v,e,s,true);
        SerializedPayload_t input(static_cast<uint32_t>(ours.size()));std::memcpy(input.data,ours.data(),ours.size());input.length=static_cast<uint32_t>(ours.size());input.encapsulation=vendor.encapsulation;
        check(union_pub.deserialize(&input,&out)&&out.choice()._d()==d&&(d==0?out.choice().number()==s.number:out.choice().text()==s.text),"Fast DDS union decode");
        std::cout<<"SERIALIZATION PASS Fast DDS UNION XCDR1 bytes="<<ours.size()<<" exact="<<(ours==wire)<<std::endl;
    }

}
