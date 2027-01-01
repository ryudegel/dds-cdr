// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include <cstdlib>
using namespace dds::cdr;
static void check(bool v){if(!v)std::abort();}
static bool put(CdrBuffer& b,void*){uint32_t x=7;return b.write_scalar(&x,4);}
static bool get(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4)&&x==7;}
static bool put_mut(CdrBuffer& b,void*){return Xcdr2Codec::write_member_header(b,1,false,2)&&put(b,nullptr);}
static bool get_mut(CdrBuffer& b,void*){MemberHeader h;return Xcdr2Codec::read_member_header(b,h)&&h.id==1&&get(b,nullptr)&&b.position()==h.end;}
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer invalid(version,endian);
        const auto kind=static_cast<Extensibility>(99);
        size_t calls=0;
        auto body=[](CdrBuffer&,void* ctx){++*static_cast<size_t*>(ctx);return true;};
        check(!AggregateCodec::write(invalid,kind,body,&calls)&&calls==0&&invalid.position()==0&&invalid.bytes().empty());
        const uint8_t raw[]={0,0,0,0};
        check(invalid.borrow_input(raw,sizeof(raw)));
        check(!AggregateCodec::read(invalid,kind,body,&calls)&&calls==0&&invalid.position()==0);
    }
    for(auto e:{Extensibility::FINAL,Extensibility::APPENDABLE,Extensibility::MUTABLE}){
        CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
        check(AggregateCodec::write(b,e,e==Extensibility::MUTABLE?put_mut:put,nullptr));
        std::vector<uint8_t> g;
        if(e==Extensibility::APPENDABLE)g={4,0,0,0};
        if(e==Extensibility::MUTABLE)g={8,0,0,0,1,0,0,0x20};
        g.insert(g.end(),{7,0,0,0});
        check(b.bytes()==g);check(b.load(g.data(),g.size()));
        check(AggregateCodec::read(b,e,e==Extensibility::MUTABLE?get_mut:get,nullptr)&&b.remaining()==0);
    }
    CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
    check(AggregateCodec::write_optional(b,true,put,nullptr));
    check(AggregateCodec::write_optional(b,false,nullptr,nullptr));
    const std::vector<uint8_t> g={1,0,0,0,7,0,0,0,0};
    check(b.bytes()==g);check(b.load(g.data(),g.size()));
    bool p=false;check(AggregateCodec::read_optional(b,p,get,nullptr)&&p);
    check(AggregateCodec::read_optional(b,p,nullptr,nullptr)&&!p);
    CdrBuffer u(CdrVersion::XCDR1,Endianness::LITTLE);
    check(AggregateCodec::union_body(u,put,put,nullptr));
    check(u.bytes()==std::vector<uint8_t>({7,0,0,0,7,0,0,0}));
    check(u.load(u.bytes().data(),u.bytes().size()));check(AggregateCodec::union_body(u,get,get,nullptr));
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        for(bool mu:{false,true}){
            CdrBuffer m(v,e);
            size_t marker=0;
            if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(m,marker));
            for(uint32_t id:{1u,2u}){
                if(v==CdrVersion::XCDR2)check(Xcdr2Codec::write_member_header(m,id,id==2&&mu,2));
                else check(Xcdr1Codec::write_parameter_header(m,id,id==2&&mu,4));
                check(put(m,nullptr));
            }
            if(v==CdrVersion::XCDR2)check(Xcdr2Codec::end_delimited(m,marker));
            else check(Xcdr1Codec::write_sentinel(m));
            check(m.load(m.bytes().data(),m.bytes().size()));
            auto reader=[](CdrBuffer& buf,uint32_t id,void*){return id==1?(get(buf,nullptr)?MemberResult::HANDLED:MemberResult::ERROR):MemberResult::UNKNOWN;};
            check(AggregateCodec::read_mutable(m,reader,nullptr)==!mu);
        }
        CdrBuffer o(CdrVersion::XCDR1,e);
        check(AggregateCodec::write_optional_xcdr1(o,3,true,4,put,nullptr));
        check(AggregateCodec::write_optional_xcdr1(o,4,false,0,nullptr,nullptr));
        check(o.load(o.bytes().data(),o.bytes().size()));
        bool present=false;
        check(AggregateCodec::read_optional_xcdr1(o,3,present,get,nullptr)&&present);
        check(AggregateCodec::read_optional_xcdr1(o,4,present,nullptr,nullptr)&&!present);
        CdrBuffer branch(v,e);
        auto select=[](CdrBuffer& buf,void*,BodyCodec& fn){uint8_t d=2; if(!buf.write_scalar(&d,1))return false;fn=put;return true;};
        check(AggregateCodec::selected_union(branch,select,nullptr));
        check(branch.bytes().size()==8);
        check(branch.load(branch.bytes().data(),branch.bytes().size()));
        auto decode=[](CdrBuffer& buf,void*,BodyCodec& fn){uint8_t d=0;if(!buf.read_scalar(&d,1)||d!=2)return false;fn=get;return true;};
        check(AggregateCodec::selected_union(branch,decode,nullptr));
    }
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(int mode=0;mode<3;++mode){
        CdrBuffer m(v,e);
        size_t marker=0;
        if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(m,marker));
        check(AggregateCodec::write_mutable_member(m,0,true,4,put,nullptr));
        if(mode!=2)check(AggregateCodec::write_mutable_member(m,mode==1?0u:5u,false,4,put,nullptr));
        if(v==CdrVersion::XCDR2)check(Xcdr2Codec::end_delimited(m,marker));
        else check(Xcdr1Codec::write_sentinel(m));
        check(m.load(m.bytes().data(),m.bytes().size()));
        auto select=[](void*,uint32_t& id,BodyCodec& fn){id=5;fn=get;return true;};
        check(AggregateCodec::read_mutable_union(m,get,select,nullptr)==(mode==0));
        if(mode!=0)check(m.position()==0);
    }
    CdrBuffer aligned(CdrVersion::XCDR1,Endianness::LITTLE);
    auto put64=[](CdrBuffer& b,void*){uint64_t x=1;return b.write_scalar(&x,8);};
    check(AggregateCodec::write_mutable_member(aligned,1,false,8,put64,nullptr));
    check(aligned.bytes()==std::vector<uint8_t>({1,0,8,0,1,0,0,0,0,0,0,0}));
    CdrBuffer limited(CdrVersion::XCDR2,Endianness::LITTLE,5);
    check(!ValueCodec::write_string(limited,"abc",3)&&limited.bytes().empty());
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        auto select=[](void*,uint32_t& id,BodyCodec& fn){id=5;fn=get;return true;};
        auto encode=[](void*,uint32_t& id,BodyCodec& fn){id=5;fn=put;return true;};
        CdrBuffer union_sample(v,e);
        check(AggregateCodec::write_mutable_union(union_sample,put,4,encode,4,nullptr));
        check(union_sample.load(union_sample.bytes().data(),union_sample.bytes().size()));
        check(AggregateCodec::read_mutable_union(union_sample,get,select,nullptr));
        CdrBuffer reversed(v,e);size_t marker=0;
        if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(reversed,marker));
        check(AggregateCodec::write_mutable_member(reversed,5,false,4,put,nullptr));
        check(AggregateCodec::write_mutable_member(reversed,0,true,4,put,nullptr));
        if(v==CdrVersion::XCDR2)check(Xcdr2Codec::end_delimited(reversed,marker));
        else check(Xcdr1Codec::write_sentinel(reversed));
        const auto raw=reversed.bytes();
        for(size_t n=0;n<raw.size();++n){
            check(reversed.load(raw.data(),n));
            check(!AggregateCodec::read_mutable_union(reversed,get,select,nullptr)&&reversed.position()==0);
        }
        check(reversed.load(raw.data(),raw.size()));
        check(AggregateCodec::read_mutable_union(reversed,get,select,nullptr));
    }
    for(bool mu:{false,true}){
        CdrBuffer ignored_pid(CdrVersion::XCDR1,Endianness::LITTLE);
        const std::vector<uint8_t> raw={3,static_cast<uint8_t>(mu?0x7f:0x3f),1,0,0xaa,0,0,0,2,0x7f,0,0};
        check(ignored_pid.load(raw.data(),raw.size()));
        ParameterHeader h;
        check(Xcdr1Codec::read_parameter_header(ignored_pid,h)&&h.sentinel&&ignored_pid.position()==raw.size());
        for(size_t n=0;n<raw.size();++n){
            check(ignored_pid.load(raw.data(),n));
            check(!Xcdr1Codec::read_parameter_header(ignored_pid,h)&&ignored_pid.position()==0);
        }
    }
}
