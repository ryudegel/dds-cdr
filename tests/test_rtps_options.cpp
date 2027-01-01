// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <array>
#include <cstdlib>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto enc:{Encoding::PLAIN,Encoding::DELIMITED,Encoding::PARAMETER_LIST}){
        if(v==CdrVersion::XCDR1&&enc==Encoding::DELIMITED)continue;
        CdrBuffer b(v,e);
        check(write_encapsulation(b,enc,WireContext::RTPS));
        const auto id=b.bytes().at(1);
        struct Sample {std::array<uint8_t,4> header;Encapsulation out;};
        Sample aliased{{0,id,0,0},{}};
        aliased.out.padding=99;
        const auto* sample=reinterpret_cast<const uint8_t*>(&aliased);
        check(!inspect_encapsulation(sample,sizeof(aliased),WireContext::RTPS,aliased.out)&&aliased.out.padding==99);
        check(!inspect_encapsulation(sample,sizeof(aliased),WireContext::RTPS,aliased.out,RtpsOptionsPolicy::IGNORE_UNASSIGNED)&&aliased.out.padding==99);
        Encapsulation independent;
        check(inspect_encapsulation(sample,sizeof(aliased),WireContext::RTPS,independent)&&independent.padding==0);
        CdrBuffer invalid(v,e);
        check(!write_encapsulation(invalid,enc,static_cast<WireContext>(99))&&invalid.position()==0&&invalid.bytes().empty());
        for(uint8_t pad:{uint8_t(0),uint8_t(1),uint8_t(2),uint8_t(3)})
        for(uint8_t high:{uint8_t(0),uint8_t(1),uint8_t(128),uint8_t(255)})
        for(uint8_t flags:{uint8_t(0),uint8_t(4),uint8_t(128),uint8_t(252)}){
            std::array<uint8_t,12> raw{0,id,high,static_cast<uint8_t>(flags|pad),7,8,9,10,1,2,3,4};
            const bool strict=high==0&&flags==0;
            Encapsulation out;out.padding=99;
            check(inspect_encapsulation(raw.data(),8,WireContext::RTPS,out)==strict);
            check(out.padding==(strict?pad:99));
            check(inspect_encapsulation(raw.data(),8,WireContext::RTPS,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
            check(out.padding==pad&&out.encoding==enc&&out.version==v&&out.endian==e);
            check(b.borrow_input(raw.data(),raw.size())&&b.set_payload_end(8));
            out.padding=99;
            check(read_encapsulation(b,WireContext::RTPS,out)==strict);
            if(!strict)check(b.position()==0&&b.remaining()==8&&out.padding==99);
            check(b.borrow_input(raw.data(),raw.size())&&b.set_payload_end(8));
            {CdrBuffer::ReadTransaction tx(b);
                check(read_encapsulation(b,WireContext::RTPS,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
                check(b.position()==4&&b.remaining()==size_t(4-pad)&&out.padding==pad);
            }
            check(b.position()==0&&b.remaining()==8);
            check(read_encapsulation(b,WireContext::RTPS,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
            check(b.remaining()==size_t(4-pad));
            if(v==CdrVersion::XCDR1&&enc==Encoding::PLAIN){
                check(b.borrow_input(raw.data(),raw.size())&&b.set_payload_end(8));
                auto parsed=e==Endianness::LITTLE?Endianness::BIG:Endianness::LITTLE;
                check(Xcdr1Codec::read_plain_header(b,parsed)==strict);
                if(!strict)check(parsed!=e&&b.position()==0);
                check(b.borrow_input(raw.data(),raw.size())&&b.set_payload_end(8));
                check(Xcdr1Codec::read_plain_header(b,parsed,RtpsOptionsPolicy::IGNORE_UNASSIGNED)&&parsed==e&&b.remaining()==size_t(4-pad));
            }
            if(pad){
                check(b.borrow_input(raw.data(),7));out.padding=99;
                check(!read_encapsulation(b,WireContext::RTPS,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED)&&b.position()==0&&out.padding==99);
                check(!inspect_encapsulation(raw.data(),4,WireContext::RTPS,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
            }
            raw[0]=1;
            check(!inspect_encapsulation(raw.data(),8,WireContext::RTPS,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
            check(b.reset_output());
        }
        check(write_encapsulation(b,enc,WireContext::XTYPES));
        // R26-08: independent expected Table 39 identifier and explicit
        // zero options, including size calculator/origin parity.
        const unsigned base_id=v==CdrVersion::XCDR1?(enc==Encoding::PLAIN?0u:2u):
            (enc==Encoding::PLAIN?0x10u:enc==Encoding::PARAMETER_LIST?0x12u:0x14u);
        const std::vector<uint8_t> expected{0,static_cast<uint8_t>(base_id+(e==Endianness::LITTLE)),0,0};
        check(b.bytes()==expected&&b.position()==4);
        CdrSizeCalculator calc(v);check(calc.encapsulation()&&calc.size()==4);
        const uint64_t value=0x0102030405060708ULL;
        check(b.write_scalar(&value,8)&&calc.scalar(8)&&calc.size()==12&&b.bytes().size()==12);
        auto xtypes_sample=b.bytes();Encapsulation parsed;parsed.padding=99;
        for(size_t n=0;n<4;++n){
            check(!inspect_encapsulation(xtypes_sample.data(),n,WireContext::XTYPES,parsed)&&parsed.padding==99);
            check(b.borrow_input(xtypes_sample.data(),n));
            check(!read_encapsulation(b,WireContext::XTYPES,parsed)&&b.position()==0&&parsed.padding==99);
        }
        check(b.borrow_input(xtypes_sample.data(),xtypes_sample.size())&&read_encapsulation(b,WireContext::XTYPES,parsed));
        uint64_t decoded=0;check(parsed.encoding==enc&&parsed.padding==0&&b.position()==4&&b.read_scalar(&decoded,8)&&decoded==value&&b.remaining()==0);
        check(b.reset_output()&&write_encapsulation(b,enc,WireContext::XTYPES));
        auto raw=b.bytes();
        raw.at(2)=1;
        Encapsulation out;
        check(!inspect_encapsulation(raw.data(),raw.size(),WireContext::XTYPES,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
        raw.at(2)=0;raw.at(3)=1;
        check(!inspect_encapsulation(raw.data(),raw.size(),WireContext::XTYPES,out,RtpsOptionsPolicy::IGNORE_UNASSIGNED));
        check(b.reset_output());
    }
}
