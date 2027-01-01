// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/ValueCodec.h"
#include <fastcdr/Cdr.h>
#include <fastcdr/FastBuffer.h>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace dc=dds::cdr;
namespace fc=eprosima::fastcdr;
using Map=std::map<uint32_t,std::string>;
using Entry=std::pair<uint32_t,std::string>;
constexpr size_t bound=256u*1024u;
static void check(bool ok,const char* reason){
    if(!ok){std::cerr<<reason<<'\n';std::abort();}
}
static bool put(dc::CdrBuffer& b,size_t i,void* context){
    const auto& entry=static_cast<const std::vector<Entry>*>(context)->at(i);
    return b.write_scalar(&entry.first,4)&&dc::ValueCodec::write_string(b,entry.second,bound);
}
static bool get(dc::CdrBuffer& b,size_t,void* context){
    uint32_t key=0;std::string value;
    return b.read_scalar(&key,4)&&dc::ValueCodec::read_string(b,value,bound)
        &&static_cast<Map*>(context)->emplace(key,std::move(value)).second;
}
static std::vector<uint8_t> encode_ours(dc::CdrVersion version,dc::Endianness endian,const Map& input){
    dc::CdrBuffer b(version,endian);
    std::vector<Entry> entries(input.begin(),input.end());
    check(dc::CollectionCodec::write(b,dc::CollectionKind::MAP,false,entries.size(),32,
        put,&entries,dc::Xcdr2MapProfile::COUNTED),"dds-cdr write");
    return b.bytes();
}
static void decode_ours(dc::CdrVersion version,dc::Endianness endian,const std::vector<uint8_t>& wire,const Map& expected){
    dc::CdrBuffer b(version,endian);Map result;size_t count=99;
    check(b.borrow_input(wire.data(),wire.size()),"dds-cdr bind");
    check(dc::CollectionCodec::read(b,dc::CollectionKind::MAP,false,0,32,get,&result,count,
        dc::Xcdr2MapProfile::COUNTED),"dds-cdr read");
    check(count==expected.size()&&result==expected&&b.remaining()==0,"dds-cdr map equality/exact consumption");
}
static std::vector<uint8_t> encode_vendor(fc::CdrVersion version,fc::Cdr::Endianness endian,const Map& input){
    // Prezero storage so unspecified alignment bytes are deterministic.
    std::vector<char> storage(512u*1024u,0);
    fc::FastBuffer buffer(storage.data(),storage.size());
    fc::Cdr cdr(buffer,endian,version);
    cdr.serialize(input);
    const size_t length=cdr.get_serialized_data_length();
    check(length<=storage.size(),"Fast-CDR output size");
    const auto* first=reinterpret_cast<const uint8_t*>(storage.data());
    return {first,first+length};
}
static void decode_vendor(fc::CdrVersion version,fc::Cdr::Endianness endian,const std::vector<uint8_t>& wire,const Map& expected){
    std::vector<char> storage(wire.begin(),wire.end());
    fc::FastBuffer buffer(storage.data(),storage.size());
    fc::Cdr cdr(buffer,endian,version);
    Map result;
    cdr.deserialize(result);
    check(result==expected&&cdr.get_serialized_data_length()==wire.size(),"Fast-CDR map equality/exact consumption");
}
int main(){
    const std::vector<Map> samples={
        {},{{7,"A"}},{{7,"A"},{8,"BCD"},{12,""}},{{7,std::string(131073,'X')},{9,"tail"}}
    };
    try{
        for(auto version:{dc::CdrVersion::XCDR1,dc::CdrVersion::XCDR2})
        for(auto endian:{dc::Endianness::LITTLE,dc::Endianness::BIG})
        for(const auto& sample:samples){
            const auto vendor_version=version==dc::CdrVersion::XCDR1?fc::CdrVersion::XCDRv1:fc::CdrVersion::XCDRv2;
            const auto vendor_endian=endian==dc::Endianness::LITTLE?fc::Cdr::LITTLE_ENDIANNESS:fc::Cdr::BIG_ENDIANNESS;
            const auto ours=encode_ours(version,endian,sample);
            const auto vendor=encode_vendor(vendor_version,vendor_endian,sample);
            std::cout<<"XCDR"<<(version==dc::CdrVersion::XCDR1?1:2)<<' '
                <<(endian==dc::Endianness::LITTLE?"LE":"BE")
                <<" entries="<<sample.size()<<" ours="<<ours.size()<<" vendor="<<vendor.size()<<std::endl;
            decode_ours(version,endian,ours,sample);
            decode_vendor(vendor_version,vendor_endian,vendor,sample);
            decode_ours(version,endian,vendor,sample);
            decode_vendor(vendor_version,vendor_endian,ours,sample);
            check(ours==vendor,"wire bytes differ (including zeroed alignment)");
        }
    }catch(const std::exception& ex){
        std::cerr<<"interop exception: "<<ex.what()<<'\n';return 1;
    }
    std::cout<<"16 map cases; both directions and self roundtrips verified\n";
}
