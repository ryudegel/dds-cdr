// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);
        check(b.set_string_validation(StringValidation::Strict));
        const std::string s=u8"\ud55cA";
        const std::u16string w=u"\ud55cA\U0001f600";
        const ValueCodec::Float128 bits{0x3f,0xff};
        std::vector<uint8_t> octets(70000,0x42);
        check(s.size()==4&&w.size()==4);
        check(ValueCodec::write_string(b,s,s.size()));
        check(ValueCodec::write_wstring(b,w,w.size()));
        check(ValueCodec::write_bool(b,true));
        check(ValueCodec::write_enum(b,-7,8));
        check(ValueCodec::write_bitmask(b,5,3));
        check(ValueCodec::write_float128(b,bits));
        check(ValueCodec::write_primitive_sequence(b,octets.data(),octets.size(),1,octets.size()));
        auto wire=b.bytes();
        check(wire.size()>65536&&b.borrow_input(wire.data(),wire.size()-1));
        std::string sr;std::u16string wr;bool flag=false;int32_t en=0;uint64_t mask=0;ValueCodec::Float128 got{};
        check(ValueCodec::read_string(b,sr,s.size())&&sr==s);
        check(ValueCodec::read_wstring(b,wr,w.size())&&wr==w);
        check(ValueCodec::read_bool(b,flag)&&flag);
        check(ValueCodec::read_enum(b,en,8)&&en==-7);
        check(ValueCodec::read_bitmask(b,mask,3)&&mask==5);
        check(ValueCodec::read_float128(b,got)&&got==bits);
        const size_t start=b.position();std::vector<uint8_t> output{0x99};
        check(!ValueCodec::read_primitive_sequence(b,output,1,octets.size())&&b.position()==start&&output==std::vector<uint8_t>{0x99});
        check(b.borrow_input(wire.data(),wire.size())&&b.seek(start));
        check(ValueCodec::read_primitive_sequence(b,output,1,octets.size())&&output==octets&&b.remaining()==0);
        // 잘못된 UTF-8을 구조 검사는 통과시키지만 Strict는 거부한다.
        const std::vector<uint8_t> invalid=e==Endianness::LITTLE?std::vector<uint8_t>{2,0,0,0,0xc0,0}:std::vector<uint8_t>{0,0,0,2,0xc0,0};
        check(b.borrow_input(invalid.data(),invalid.size()));
        sr="unchanged";
        check(!ValueCodec::read_string(b,sr,1)&&sr=="unchanged"&&b.position()==0);
        check(b.set_string_validation(StringValidation::Basic)&&ValueCodec::read_string(b,sr,1)&&sr.size()==1);
        check(b.reset_output());
    }
    std::cout<<"values: 4 configurations PASS\n";
}
