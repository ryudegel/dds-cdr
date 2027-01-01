// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <stdexcept>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct State{std::vector<uint8_t> data;size_t calls=0;};
static bool put(CdrBuffer& b,void* p){
    auto& s=*static_cast<State*>(p);++s.calls;
    return b.write_bytes(s.data.data(),s.data.size());
}
static void word(std::vector<uint8_t>& out,uint32_t v,bool le){
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<uint8_t>(v>>(8*(le?i:3-i))));
}
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(bool mu:{false,true})
    for(uint32_t id:{1u,0x12345u})
    for(size_t n:{size_t(0),size_t(1),size_t(8),size_t(65535),size_t(65536),size_t(131073)}){
        const bool le=endian==Endianness::LITTLE,v1=version==CdrVersion::XCDR1;
        State state{std::vector<uint8_t>(n,0x51),0};
        const uint8_t prefix=7;
        CdrSizeCalculator size(version);
        check(size.bytes(1)&&size.sized_member_header(id));
        check(size.bytes(n));
        CdrBuffer b(version,endian,size.size());
        check(b.reserve_output(size.size())&&b.write_bytes(&prefix,1));
        check(AggregateCodec::write_mutable_member_sized(b,id,mu,put,&state)&&state.calls==1);
        std::vector<uint8_t> expected{prefix,0,0,0};
        if(v1){
            word(expected,le?0x00087f01u:0x7f010008u,le);
            word(expected,id|(mu?0x40000000u:0u),le);
        }else word(expected,id|0x40000000u|(mu?0x80000000u:0u),le);
        word(expected,static_cast<uint32_t>(n),le);
        expected.insert(expected.end(),state.data.begin(),state.data.end());
        check(b.bytes()==expected&&b.position()==expected.size()&&size.size()==expected.size());
        check(b.borrow_input(expected.data(),expected.size())&&b.seek(1));
        if(v1){ParameterHeader h;check(Xcdr1Codec::read_parameter_header(b,h)&&h.id==id&&h.must_understand==mu&&h.end==expected.size());}
        else{MemberHeader h;check(Xcdr2Codec::read_member_header(b,h)&&h.id==id&&h.must_understand==mu&&h.length_code==4&&h.end==expected.size());}
        std::vector<uint8_t> out(n);
        check(b.read_bytes(out.data(),out.size())&&out==state.data&&b.remaining()==0);
        check(b.reset_output()&&b.write_bytes(&prefix,1));
        const auto before=b.bytes();
        auto fail=[](CdrBuffer& buf,void* p){check(put(buf,p));return false;};
        check(!AggregateCodec::write_mutable_member_sized(b,id,mu,fail,&state)&&b.bytes()==before&&b.position()==1);
        auto throws=[](CdrBuffer& buf,void* p)->bool{check(put(buf,p));throw std::runtime_error("rollback");};
        bool caught=false;
        try{AggregateCodec::write_mutable_member_sized(b,id,mu,throws,&state);}catch(const std::runtime_error&){caught=true;}
        check(caught&&b.bytes()==before&&b.position()==1&&b.idle());
        {CdrBuffer::WriteTransaction outer(b);check(AggregateCodec::write_mutable_member_sized(b,id,mu,put,&state));}
        check(b.bytes()==before&&b.position()==1&&b.idle());
        CdrBuffer tight(version,endian,expected.size()-1);
        check(tight.write_bytes(&prefix,1));
        check(!AggregateCodec::write_mutable_member_sized(tight,id,mu,put,&state)&&tight.bytes()==before&&tight.position()==1);
    }
    // Nested encoding and XCDR1 member-origin alignment.
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrSizeCalculator size(version);
        check(size.bytes(1)&&size.sized_member_header(5));
        if(version==CdrVersion::XCDR1){CdrSizeCalculator::ScopedOrigin scope(size);check(size.scalar(8));}
        else check(size.scalar(8));
        CdrBuffer b(version,endian,size.size());
        const uint8_t prefix=7;
        auto scalar=[](CdrBuffer& buf,void*){const uint64_t x=123;return buf.write_scalar(&x,8);};
        auto nested=[&](CdrBuffer& buf){return AggregateCodec::write_mutable_member_sized(buf,5,true,scalar,nullptr);};
        check(b.write_bytes(&prefix,1)&&nested(b));
        auto wire=b.bytes();check(wire.size()==size.size());
        check(b.borrow_input(wire.data(),wire.size())&&b.seek(1));
        if(version==CdrVersion::XCDR1){
            ParameterHeader h;check(Xcdr1Codec::read_parameter_header(b,h)&&h.end==wire.size());
            CdrBuffer::ScopedOrigin origin(b);
            uint64_t x=0;check(b.read_scalar(&x,8)&&x==123&&b.remaining()==0);
        }else{
            MemberHeader h;check(Xcdr2Codec::read_member_header(b,h)&&h.end==wire.size());
            uint64_t x=0;check(b.read_scalar(&x,8)&&x==123&&b.remaining()==0);
        }
    }
    // REV-05: API sentinel must never be serialized as a member ID.
    // Preserve the upper 28-bit range otherwise (DDSXTY14-8).
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        for(uint32_t id:{0x0fffbfffu,0x0fffc000u,0x0ffffffeu,0x0fffffffu,0x10000000u,0xffffffffu}){
            const bool valid=id<0x0fffffffu;
            CdrBuffer buffer(version,endian);
            State state{std::vector<uint8_t>(4,0x51),0};
            const uint8_t prefix=7;
            check(buffer.write_bytes(&prefix,1));
            const auto before=buffer.bytes();
            CdrSizeCalculator size(version);
            check(size.bytes(1)&&size.sized_member_header(id)==valid);
            if(!valid)check(size.size()==1);
            check(AggregateCodec::write_mutable_member_sized(buffer,id,false,put,&state)==valid);
            check(state.calls==(valid?1u:0u));
            if(!valid)check(buffer.bytes()==before&&buffer.position()==1);
            check(buffer.reset_output());
            check(AggregateCodec::write_mutable_member(buffer,id,false,4,put,&state)==valid);
            check(buffer.reset_output());
            check(AggregateCodec::write_mutable_member_compact(buffer,id,false,4,put,&state)==valid);
            check(buffer.reset_output());
            if(version==CdrVersion::XCDR1){
                check(Xcdr1Codec::write_parameter_header(buffer,id,false,4)==valid);
                CdrSizeCalculator header(version);
                check(header.parameter_header(id,4)==valid);
            }else{
                check(Xcdr2Codec::write_member_header(buffer,id,false,2)==valid);
                check(buffer.reset_output());
                auto empty=[](CdrBuffer& out,void*){const uint32_t zero=0;return out.write_scalar(&zero,4);};
                check(AggregateCodec::write_mutable_member_reused_length(buffer,id,false,5,empty,nullptr)==valid);
            }
            if(!valid)check(buffer.bytes().empty()&&buffer.position()==0);
        }
    }

}
