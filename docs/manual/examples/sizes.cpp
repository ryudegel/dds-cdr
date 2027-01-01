// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    const std::vector<uint8_t> payload(70000,0x42);
    size_t cases=0;
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrSizeCalculator s(v);check(s.encapsulation()&&s.scalar(1)&&s.string(4)&&s.sequence(payload.size(),1)&&s.finish_rtps_encapsulation());
        CdrBuffer b(v,e);check(b.reserve_output(s.size()));
        const uint8_t tag=1;
        check(write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS)&&b.write_scalar(&tag,1)&&ValueCodec::write_string(b,"abcd",4)&&ValueCodec::write_primitive_sequence(b,payload.data(),payload.size(),1,payload.size())&&finish_rtps_encapsulation(b));
        check(b.bytes().size()==s.size());
        CdrSizeCalculator tight(v,s.size()-1);
        check(tight.encapsulation()&&tight.scalar(1)&&tight.string(4));
        const auto old=tight.size();
        if(!tight.sequence(payload.size(),1))check(tight.size()==old);
        else {const auto before=tight.size();check(!tight.finish_rtps_encapsulation()&&tight.size()==before);}
        const auto raw=b.bytes(); Encapsulation h;check(b.borrow_input(raw.data(),raw.size())&&read_encapsulation(b,WireContext::RTPS,h));
        uint8_t t=0;std::string text;std::vector<uint8_t> decoded;
        check(b.read_scalar(&t,1)&&t==tag&&ValueCodec::read_string(b,text,4)&&text=="abcd"&&ValueCodec::read_primitive_sequence(b,decoded,1,payload.size())&&decoded==payload&&b.remaining()==0);check(b.reset_output());++cases;
    }
    std::cout<<"sizes PASS cases="<<cases<<'\n';
}
