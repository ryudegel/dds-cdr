// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "sample.h"
#include <fastrtps/types/DynamicData.h>
#include <fastrtps/types/DynamicDataFactory.h>
#include <fastrtps/types/DynamicTypeBuilder.h>
#include <fastrtps/types/DynamicTypeBuilderFactory.h>
#include <fastrtps/types/DynamicPubSubType.h>
#include <fastdds/rtps/common/SerializedPayload.h>
#include <cstring>
using namespace interop;
namespace ft=eprosima::fastrtps::types;
using eprosima::fastrtps::rtps::SerializedPayload_t;
static void ok(const ft::ReturnCode_t& rc){check(rc==ft::ReturnCode_t::RETCODE_OK,"Fast DDS dynamic API");}
int main(){
    auto* factory=ft::DynamicTypeBuilderFactory::get_instance();
    auto* builder=factory->create_struct_builder();
    ok(builder->set_name("InteropSample"));
    ok(builder->add_member(0,"tag",factory->create_uint32_type()));
    ok(builder->add_member(1,"stamp",factory->create_uint64_type()));
    ok(builder->add_member(2,"text",factory->create_string_type(262144)));
    const auto type=builder->build();
    ft::DynamicPubSubType pub(type);
    auto* data_factory=ft::DynamicDataFactory::get_instance();
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65537),size_t(131073)}){
        const auto expected=sample(n);
        auto* src=data_factory->create_data(type);
        auto* dst=data_factory->create_data(type);
        check(src&&dst,"create DynamicData");
        ok(src->set_uint32_value(expected.tag,0));ok(src->set_uint64_value(expected.stamp,1));ok(src->set_string_value(expected.text,2));
        SerializedPayload_t vendor(512u*1024u);
        check(pub.serialize(src,&vendor),"Fast DDS serialize");
        check(vendor.length>=4,"Fast DDS header");
        const std::vector<uint8_t> wire(vendor.data,vendor.data+vendor.length);
        const auto endian=wire[1]==1?dc::Endianness::LITTLE:dc::Endianness::BIG;
        decode(dc::CdrVersion::XCDR1,endian,dc::Extensibility::FINAL,wire,expected,true);
        const auto ours=encode(dc::CdrVersion::XCDR1,endian,dc::Extensibility::FINAL,expected,true);
        SerializedPayload_t input(static_cast<uint32_t>(ours.size()));
        std::memcpy(input.data,ours.data(),ours.size());input.length=static_cast<uint32_t>(ours.size());input.encapsulation=vendor.encapsulation;
        check(pub.deserialize(&input,dst),"Fast DDS deserialize");
        Sample actual;ok(dst->get_uint32_value(actual.tag,0));ok(dst->get_uint64_value(actual.stamp,1));ok(dst->get_string_value(actual.text,2));
        check(equal(actual,expected),"Fast DDS semantic equality");
        std::cout<<"Fast DDS XCDR1 n="<<n<<" ours="<<ours.size()<<" vendor="<<wire.size()<<" exact="<<(ours==wire)<<std::endl;
        ok(data_factory->delete_data(src));ok(data_factory->delete_data(dst));
    }
    factory->delete_builder(builder);
    std::cout<<"5 Fast DDS DynamicPubSubType bidirectional cases passed\n";
}
