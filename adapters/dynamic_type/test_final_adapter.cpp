#include "FinalAdapter.h"
#include <cstdlib>
#include <iostream>
using namespace dds::cdr;
using namespace dds::cdr::dss_adapter;
static void check(bool b){if(!b)std::abort();}
int main(){
    DSS::CTypeRegistry registry;
    using K=DSS::FieldKind;
    check(registry.define_struct("Adapter::Report").add_field("flag",K::BOOLEAN)
          .add_field("tag",K::UINT32).add_field("stamp",K::UINT64)
          .add_field("name",K::STRING,false,false,false,256)
          .add_array("matrix",K::UINT16,{2,3}).add_sequence("payload",K::BYTE,-1).ok());
    check(!FinalAdapter::compile_final(registry,"Adapter::Report"));
    auto src=DSS::CDynamicInstance::create(registry,"Adapter::Report");
    auto dst=DSS::CDynamicInstance::create(registry,"Adapter::Report");
    check(src&&dst);
    auto adapter=FinalAdapter::compile_final(registry,"Adapter::Report");
    check(bool(adapter));
    check(src->set_bool("flag",true)&&src->set_uint64("tag",0x12345678u)&&
          src->set_uint64("stamp",0x123456789abcdef0ull)&&src->set_from_string("name","report"));
    const uint16_t matrix[]={0,1,2,3,4,65535};
    check(src->set_raw_bytes("matrix",reinterpret_cast<const uint8_t*>(matrix),sizeof(matrix)));
    const uint16_t order=1;
    const bool host_le=*reinterpret_cast<const uint8_t*>(&order)==1;
    for(size_t n:{0u,1u,65535u,65536u,65537u,131073u,1048576u,10485760u}){
        std::vector<uint8_t> data(n);
        for(size_t i=0;i<n;++i)data[i]=static_cast<uint8_t>(i*17u+3u);
        check(src->set_raw_bytes("payload",data));
        for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2}){
            for(auto e:{Endianness::LITTLE,Endianness::BIG}){
                for(bool pad:{false,true}){
                    std::vector<uint8_t> wire;
                    check(adapter->serialize(*src,v,e,wire,pad));
                    if(host_le&&!pad&&v==CdrVersion::XCDR1&&e==Endianness::LITTLE)
                        check(wire==src->to_cdr_buffer());
                    check(adapter->deserialize(wire.data(),wire.size(),*dst));
                    check(dst->get_as_bool("flag")&&dst->get_as_uint64("tag")==0x12345678u&&
                          dst->get_as_uint64("stamp")==0x123456789abcdef0ull&&
                          dst->get_as_string("name")=="report"&&dst->get_as_bytes("payload")==data&&
                          dst->get_as_bytes("matrix")==src->get_as_bytes("matrix"));
                    check(dst->set_uint64("tag",99));
                    check(!adapter->deserialize(wire.data(),wire.size()-1,*dst));
                    check(dst->get_as_uint64("tag")==99);
                }
            }
        }
        std::cout<<"ADAPTER PASS bytes="<<n<<std::endl;
    }
}
