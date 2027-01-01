// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "sample.h"
#include <dds/DCPS/Serializer.h>
#include <ace/Message_Block.h>
#include <cstring>
using namespace interop;
namespace od=OpenDDS::DCPS;
int main(){
    for(auto version:{dc::CdrVersion::XCDR1,dc::CdrVersion::XCDR2})
    for(auto endian:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65537),size_t(131073)}){
        const auto expected=sample(n);
        const od::Encoding encoding(version==dc::CdrVersion::XCDR1?od::Encoding::KIND_XCDR1:od::Encoding::KIND_XCDR2,endian==dc::Endianness::LITTLE?od::ENDIAN_LITTLE:od::ENDIAN_BIG);
        ACE_Message_Block mb(512u*1024u);
        std::memset(mb.wr_ptr(),0,mb.space());
        od::Serializer writer(&mb,encoding);
        check((writer<<static_cast<ACE_CDR::ULong>(expected.tag))&&(writer<<static_cast<ACE_CDR::ULongLong>(expected.stamp))&&(writer<<expected.text.c_str()),"OpenDDS write");
        const auto* p=reinterpret_cast<const uint8_t*>(mb.rd_ptr());
        const std::vector<uint8_t> vendor(p,p+mb.length());
        decode(version,endian,dc::Extensibility::FINAL,vendor,expected,false);
        const auto ours=encode(version,endian,dc::Extensibility::FINAL,expected,false);
        ACE_Message_Block input(ours.size());
        check(input.copy(reinterpret_cast<const char*>(ours.data()),ours.size())==0,"OpenDDS bind");
        od::Serializer reader(&input,encoding);
        ACE_CDR::ULong tag=0;ACE_CDR::ULongLong stamp=0;ACE_CDR::Char* text=nullptr;
        check((reader>>tag)&&(reader>>stamp)&&(reader>>text),"OpenDDS read");
        const bool equal_values=tag==expected.tag&&stamp==expected.stamp&&text&&expected.text==text;
        reader.free_string(text);
        check(equal_values&&input.length()==0,"OpenDDS exact consumption");
        std::cout<<"OpenDDS XCDR"<<(version==dc::CdrVersion::XCDR1?1:2)<<" "<<(endian==dc::Endianness::LITTLE?"LE":"BE")<<" n="<<n<<" exact="<<(ours==vendor)<<std::endl;
    }
    std::cout<<"20 OpenDDS Serializer bidirectional cases passed\n";
}
