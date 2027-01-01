// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CollectionCodec.h"
#include <cstdlib>
#include <iostream>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct State {size_t calls=0;uint64_t sum=0;};
static bool element(CdrBuffer& b,size_t i,void* p){
    auto& s=*static_cast<State*>(p);uint32_t a=0,c=0;
    if(!b.read_scalar(&a,4)||!b.read_scalar(&c,4)||a!=i||c!=~a)return false;
    ++s.calls;s.sum+=a;return true;
}
static void word(std::vector<uint8_t>& out,uint32_t x,Endianness e){
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?i:3-i))));
}
int main(){
    constexpr size_t count=8u*1024u*1024u,payload=count*8;
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        // Independent wire fixture: sequence<FINAL struct {uint32 a; uint32 b;}>.
        std::vector<uint8_t> wire;wire.reserve(payload+8);
        if(v==CdrVersion::XCDR2)word(wire,static_cast<uint32_t>(payload+4),e);
        word(wire,static_cast<uint32_t>(count),e);
        for(size_t i=0;i<count;++i){word(wire,static_cast<uint32_t>(i),e);word(wire,~static_cast<uint32_t>(i),e);}
        CdrBuffer b(v,e,wire.size());State dst{17,19},work;size_t bound=count;
        auto decode=[&](CdrBuffer& in,State& s){
            s={};size_t n=0;
            return CollectionCodec::read(in,CollectionKind::SEQUENCE,false,0,bound,element,&s,n,Xcdr2MapProfile::XTYPES_1_3_PRINTED,8)&&n==count&&in.remaining()==0;
        };
        check(b.borrow_input(wire.data(),wire.size()));
        check(!b.decode_atomic_with_staging(dst,work,decode)&&dst.calls==17&&dst.sum==19&&work.calls==0&&b.position()==0&&b.idle());
        check(b.configure_decode_budgets(count-1,0,16));
        check(!b.decode_atomic_with_staging(dst,work,decode)&&dst.calls==17&&work.calls==0&&b.position()==0&&b.consume_elements(count-1));
        check(b.configure_decode_budgets(count,0,16));bound=count-1;
        check(!b.decode_atomic_with_staging(dst,work,decode)&&dst.calls==17&&work.calls==0&&b.position()==0&&b.consume_elements(count));bound=count;
        check(b.borrow_input(wire.data(),wire.size()-1));
        check(!b.decode_atomic_with_staging(dst,work,decode)&&dst.calls==17&&work.calls==0&&b.position()==0&&b.consume_elements(count));
        check(b.borrow_input(wire.data(),wire.size()));
        check(b.decode_atomic_with_staging(dst,work,decode)&&dst.calls==count&&dst.sum==uint64_t(count)*(count-1)/2&&b.remaining()==0&&b.idle()&&!b.consume_elements(1));
        check(b.reset_output());wire.back()^=1;check(b.borrow_input(wire.data(),wire.size()));
        check(!b.decode_atomic_with_staging(dst,work,decode)&&dst.calls==count&&dst.sum==uint64_t(count)*(count-1)/2&&work.calls==count-1&&b.position()==0&&b.idle()&&b.consume_elements(count));
        std::cout<<"composite 64MiB PASS version="<<int(v)<<" endian="<<int(e)<<" elements="<<count<<'\n';
        check(b.reset_output());std::vector<uint8_t> empty;
        if(v==CdrVersion::XCDR2)word(empty,4,e);
        word(empty,3,e);size_t calls=0,n=99;
        auto zero=[](CdrBuffer&,size_t,void* p){++*static_cast<size_t*>(p);return true;};
        check(b.borrow_input(empty.data(),empty.size())&&b.configure_decode_budgets(2,0,16));
        check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,false,0,3,zero,&calls,n)&&calls==0&&n==99&&b.position()==0&&b.consume_elements(2));
        check(b.configure_decode_budgets(3,0,16));
        check(CollectionCodec::read(b,CollectionKind::SEQUENCE,false,0,3,zero,&calls,n)&&calls==3&&n==3&&b.remaining()==0&&!b.consume_elements(1));
    }
}
