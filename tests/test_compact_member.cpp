// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Body {std::vector<uint8_t> bytes;size_t calls=0;};
static bool put(CdrBuffer& b,void* context){
    auto& body=*static_cast<Body*>(context);++body.calls;
    return b.write_bytes(body.bytes.data(),body.bytes.size());
}
static void word(std::vector<uint8_t>& out,uint32_t value,bool le){
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<uint8_t>(value>>(8*(le?i:3-i))));
}
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(bool mu:{false,true})
    for(uint32_t length:{0u,1u,2u,3u,4u,8u,16u,65537u}){
        const bool le=endian==Endianness::LITTLE;
        const uint8_t lc=length==1?0:length==2?1:length==4?2:length==8?3:4;
        constexpr uint32_t id=0x12345;
        Body body{std::vector<uint8_t>(length,0x51),0};
        const uint8_t prefix=7;
        CdrBuffer legacy(version,endian),compact(version,endian);
        check(legacy.write_bytes(&prefix,1)&&compact.write_bytes(&prefix,1));
        check(AggregateCodec::write_mutable_member(legacy,id,mu,length,put,&body)&&body.calls==1);
        check(AggregateCodec::write_mutable_member_compact(compact,id,mu,length,put,&body)&&body.calls==2);
        CdrSizeCalculator size(version);
        check(size.bytes(1));
        if(version==CdrVersion::XCDR1){
            check(compact.bytes()==legacy.bytes());
            check(size.parameter_header(id,length)&&size.bytes(length));
            check(size.size()==compact.bytes().size());
        }else{
            std::vector<uint8_t> expected{prefix,0,0,0};
            word(expected,(mu?0x80000000u:0u)|(static_cast<uint32_t>(lc)<<28)|id,le);
            if(lc==4)word(expected,length,le);
            expected.insert(expected.end(),body.bytes.begin(),body.bytes.end());
            check(compact.bytes()==expected);
            check(size.compact_emheader(length)&&size.bytes(length)&&size.size()==expected.size());
            check(legacy.bytes().size()==expected.size()+(lc==4?0u:4u));
            check(compact.load(expected.data(),expected.size())&&compact.seek(1));
            MemberHeader member;
            check(Xcdr2Codec::read_member_header(compact,member)&&member.id==id&&member.must_understand==mu&&member.length_code==lc&&member.end==expected.size());
            std::vector<uint8_t> out(length);
            check(compact.read_bytes(out.data(),out.size())&&out==body.bytes&&compact.remaining()==0);
        }
        check(compact.reset_output()&&compact.write_bytes(&prefix,1));
        const auto prior=compact.bytes();
        check(!AggregateCodec::write_mutable_member_compact(compact,id,mu,length+1,put,&body)&&compact.bytes()==prior&&compact.position()==1);
    }
}
