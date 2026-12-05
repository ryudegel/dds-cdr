#include "sample.h"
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
}
