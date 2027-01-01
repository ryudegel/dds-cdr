// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
#include <vector>
#include <stdexcept>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
static bool put(CdrBuffer& b,void*){uint32_t x=7;return b.write_scalar(&x,4);}
struct State {uint32_t unknown=0;size_t calls=0;bool throws=false;};
static MemberResult get(CdrBuffer& b,uint32_t id,void* p){
    auto& s=*static_cast<State*>(p);++s.calls;
    if(s.throws&&id==33)throw std::runtime_error("member");
    if(id==s.unknown)return MemberResult::UNKNOWN;
    uint32_t x=0;return b.read_scalar(&x,4)&&x==7?MemberResult::HANDLED:MemberResult::ERROR;
}
static std::vector<uint8_t> sample(CdrVersion v,Endianness e,size_t n,uint32_t duplicate=0,uint32_t mu=0){
    CdrBuffer b(v,e);size_t marker=0;
    if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(b,marker));
    // Descending ID order tests independent required-list order.
    for(size_t i=n;i>0;--i)check(AggregateCodec::write_mutable_member(b,static_cast<uint32_t>(i),i==mu,4,put,nullptr));
    if(duplicate)check(AggregateCodec::write_mutable_member(b,duplicate,false,4,put,nullptr));
    check(v==CdrVersion::XCDR1?Xcdr1Codec::write_sentinel(b):Xcdr2Codec::end_delimited(b,marker));
    return b.bytes();
}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(8),size_t(32),size_t(33),size_t(65)}){
        const auto raw=sample(v,e,n);
        std::vector<uint32_t> required;
        for(size_t i=1;i<=n;++i)required.push_back(static_cast<uint32_t>(i));
        // Duplicate entries in the required list remain legal and idempotent.
        if(n)required.push_back(1);
        CdrBuffer b(v,e);State state;
        check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(n,16));
        check(AggregateCodec::read_mutable(b,get,&state,required.data(),required.size())&&state.calls==n&&b.remaining()==0&&!b.consume_elements(1));
        check(b.borrow_input(raw.data(),raw.size()));state={};
        check(AggregateCodec::read_mutable(b,get,&state)&&state.calls==n&&b.remaining()==0);
        const uint32_t missing=static_cast<uint32_t>(n+1);
        check(b.borrow_input(raw.data(),raw.size()));state={};
        check(!AggregateCodec::read_mutable(b,get,&state,&missing,1)&&b.position()==0&&b.consume_elements(n));
        if(n){
            const uint32_t unknown=1;
            check(b.borrow_input(raw.data(),raw.size()));state={unknown,0,false};
            check(!AggregateCodec::read_mutable(b,get,&state,&unknown,1)&&b.position()==0&&b.consume_elements(n));
            check(b.borrow_input(raw.data(),raw.size()));state={unknown,0,false};
            check(AggregateCodec::read_mutable(b,get,&state)&&b.remaining()==0);
            const auto must=sample(v,e,n,0,unknown);
            check(b.borrow_input(must.data(),must.size()));state={unknown,0,false};
            check(!AggregateCodec::read_mutable(b,get,&state)&&b.position()==0&&b.consume_elements(n));
            for(uint32_t id:{uint32_t(1),static_cast<uint32_t>(n)}){
                const auto dup=sample(v,e,n,id);
                check(b.borrow_input(dup.data(),dup.size())&&b.configure_decode_limits(n+1,16));state={};
                check(!AggregateCodec::read_mutable(b,get,&state)&&state.calls==n&&b.position()==0&&b.consume_elements(n+1));
                check(b.reset_output());
            }
        }
        if(n>=33){
            check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(n,16));state={0,0,true};
            bool caught=false;
            try{AggregateCodec::read_mutable(b,get,&state,required.data(),required.size());}
            catch(const std::runtime_error&){caught=true;}
            check(caught&&b.position()==0&&b.consume_elements(n));
        }
        check(b.reset_output());
    }
}
