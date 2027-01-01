// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
static bool put(CdrBuffer& b,void*){uint32_t x=7;return b.write_scalar(&x,4);}
static MemberResult get(CdrBuffer& b,uint32_t,void*){
    uint32_t x=0;return b.read_scalar(&x,4)&&x==7?MemberResult::HANDLED:MemberResult::ERROR;
}
int main(){
    using Clock=std::chrono::steady_clock;
    std::cout<<"version,endian,members,required,ns_per_read\n";
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(size_t n:{size_t(2),size_t(8),size_t(32),size_t(33),size_t(65)}){
        CdrBuffer b(v,e);size_t marker=0;
        if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(b,marker));
        std::vector<uint32_t> ids;
        for(size_t i=1;i<=n;++i){
            ids.push_back(static_cast<uint32_t>(i));
            check(AggregateCodec::write_mutable_member(b,ids.back(),false,4,put,nullptr));
        }
        check(v==CdrVersion::XCDR1?Xcdr1Codec::write_sentinel(b):Xcdr2Codec::end_delimited(b,marker));
        const auto raw=b.bytes();
        for(bool required:{false,true}){
            auto run=[&](){
                check(b.borrow_input(raw.data(),raw.size()));
                check(AggregateCodec::read_mutable(b,get,nullptr,required?ids.data():nullptr,required?ids.size():0)&&b.remaining()==0);
            };
            for(size_t i=0;i<1000;++i)run();
            constexpr size_t repeats=10000;
            const auto start=Clock::now();
            for(size_t i=0;i<repeats;++i)run();
            const double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/repeats;
            std::cout<<int(v)<<','<<int(e)<<','<<n<<','<<required<<','<<ns<<'\n';
        }
    }
}
