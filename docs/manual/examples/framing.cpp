// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    size_t frames=0,parameters=0,members=0;
    for(auto e:{Endianness::BIG,Endianness::LITTLE}){
        for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
        for(auto context:{WireContext::RTPS,WireContext::XTYPES})
        for(auto enc:{Encoding::PLAIN,Encoding::PARAMETER_LIST,Encoding::DELIMITED}){
            if(v==CdrVersion::XCDR1&&enc==Encoding::DELIMITED)continue;
            const unsigned base=v==CdrVersion::XCDR1?(enc==Encoding::PLAIN?0:2):
                context==WireContext::RTPS?(enc==Encoding::PLAIN?6:enc==Encoding::PARAMETER_LIST?10:8):
                (enc==Encoding::PLAIN?16:enc==Encoding::PARAMETER_LIST?18:20);
            const auto id=static_cast<uint8_t>(base+(e==Endianness::LITTLE));
            CdrBuffer b(v,e);check(write_encapsulation(b,enc,context));
            check((b.bytes()==std::vector<uint8_t>{0,id,0,0}));
            const uint8_t x=0x42;check(b.write_scalar(&x,1));
            const bool rtps=context==WireContext::RTPS;
            if(rtps)check(finish_rtps_encapsulation(b));
            const auto sample=b.bytes();
            check(sample.size()==(rtps?8u:5u)&&sample[3]==(rtps?3:0));
            Encapsulation h;h.padding=99;
            check(!inspect_encapsulation(sample.data(),3,context,h)&&h.padding==99);
            check(inspect_encapsulation(sample.data(),sample.size(),context,h));
            check(h.version==v&&h.endian==e&&h.encoding==enc&&h.padding==(rtps?3:0));
            check(b.borrow_input(sample.data(),sample.size())&&read_encapsulation(b,context,h));
            uint8_t y=0;check(b.position()==4&&b.remaining()==1&&b.read_scalar(&y,1)&&y==x&&b.remaining()==0);
            ++frames;
        }
        CdrBuffer a(CdrVersion::XCDR1,e);
        for(uint32_t id:{7u,0x4000u}){
            check(Xcdr1Codec::write_parameter_header(a,id,true,4));
            uint32_t x=123;check(a.write_scalar(&x,4));
        }
        check(Xcdr1Codec::write_sentinel(a));const auto raw=a.bytes();
        check(a.borrow_input(raw.data(),raw.size()));
        for(uint32_t id:{7u,0x4000u}){
            ParameterHeader h;uint32_t x=0;
            check(Xcdr1Codec::read_parameter_header(a,h)&&h.id==id&&h.must_understand&&!h.sentinel&&h.end==a.position()+4);
            check(a.read_scalar(&x,4)&&x==123&&a.position()==h.end);++parameters;
        }
        ParameterHeader h;check(Xcdr1Codec::read_parameter_header(a,h)&&h.sentinel&&a.remaining()==0);
        check(a.borrow_input(raw.data(),3));h.id=99;check(!Xcdr1Codec::read_parameter_header(a,h)&&h.id==99&&a.position()==0);
        for(uint8_t lc=0;lc<8;++lc){
            CdrBuffer b(CdrVersion::XCDR2,e);size_t marker=0;
            check(Xcdr2Codec::begin_delimited(b,marker));
            const size_t n=lc<4?(size_t(1)<<lc):lc==4?3:lc==5?2:lc==6?8:16;
            check(Xcdr2Codec::write_member_header(b,9,true,lc,static_cast<uint32_t>(n)));
            const uint32_t count=2;if(lc>=5)check(b.write_scalar(&count,4));
            std::vector<uint8_t> payload(n,0x42);check(b.write_bytes(payload.data(),payload.size()));
            check(Xcdr2Codec::end_delimited(b,marker));const auto wire=b.bytes();
            check(b.borrow_input(wire.data(),wire.size()));size_t end=0;MemberHeader m;
            check(Xcdr2Codec::read_delimited(b,end)&&end==wire.size());
            check(Xcdr2Codec::read_member_header(b,m)&&m.id==9&&m.must_understand&&m.length_code==lc&&m.end==end);
            if(lc>=5){uint32_t got=0;check(b.read_scalar(&got,4)&&got==count);}
            std::vector<uint8_t> out(n);check(b.read_bytes(out.data(),n)&&out==payload&&b.remaining()==0);
            // Remove one payload byte; bypass the outer DHEADER so the member check itself fails.
            check(b.borrow_input(wire.data(),wire.size()-1)&&b.seek(4));m.id=99;
            check(!Xcdr2Codec::read_member_header(b,m)&&m.id==99&&b.position()==4);++members;
        }
    }
    std::cout<<"framing PASS frames="<<frames<<" parameters="<<parameters<<" members="<<members<<'\n';
}
