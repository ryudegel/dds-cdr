#include "sample.h"
#include "MappingCpp.hpp"
#include <org/eclipse/cyclonedds/core/cdr/extended_cdr_v1_ser.hpp>
#include <org/eclipse/cyclonedds/core/cdr/extended_cdr_v2_ser.hpp>
using namespace interop;
using namespace org::eclipse::cyclonedds::core::cdr;
template<class Stream>void run(dc::CdrVersion v,dc::Endianness e,const Sample& s){
    const auto order=e==dc::Endianness::LITTLE?endianness::little_endian:endianness::big_endian;
    MappingCpp value(s.tag,s.stamp,s.text);
    Stream measure(order);
    check(move(measure,value,key_mode::not_key),"Cyclone C++ measure");
    std::vector<uint8_t> vendor(measure.position(),0);
    Stream writer(order);writer.set_buffer(vendor.data(),vendor.size());
    check(write(writer,value,key_mode::not_key)&&writer.position()==vendor.size(),"Cyclone C++ write");
    decode(v,e,dc::Extensibility::FINAL,vendor,s,false);
    const auto ours=encode(v,e,dc::Extensibility::FINAL,s,false);
    auto input=ours;Stream reader(order);reader.set_buffer(input.data(),input.size());MappingCpp out;
    check(read(reader,out,key_mode::not_key)&&reader.position()==input.size()&&out.tag()==s.tag&&out.stamp()==s.stamp&&out.text()==s.text,"Cyclone C++ read");
    std::cout<<"Cyclone ISO C++ XCDR"<<(v==dc::CdrVersion::XCDR1?1:2)<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" n="<<s.text.size()<<" exact="<<(ours==vendor)<<std::endl;
}
int main(){
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65537),size_t(131073)}){
        const auto s=sample(n);run<xcdr_v1_stream>(dc::CdrVersion::XCDR1,e,s);run<xcdr_v2_stream>(dc::CdrVersion::XCDR2,e,s);
    }
    std::cout<<"20 generated Cyclone ISO C++ cases passed"<<std::endl;
}
