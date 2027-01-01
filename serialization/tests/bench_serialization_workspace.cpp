// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <array>
#include <chrono>
#include <iostream>
using namespace dds::serialization;
using Clock=std::chrono::steady_clock;
void check(bool ok){if(!ok)throw std::runtime_error("benchmark validation failed");}
template<class F> double measure(size_t n,F f){for(size_t i=0;i<10;++i)check(f());auto start=Clock::now();for(size_t i=0;i<n;++i)check(f());return std::chrono::duration<double,std::nano>(Clock::now()-start).count()/n;}
int main(){
    const SlotSerializationPlan plan{SerializationSchema({{1,Kind::U32,0},{2,Kind::Octets,16u*1024u*1024u}}),{{1,Kind::U32},{2,Kind::Octets}}};
    Options o;SerializationWorkspace w(o);uint32_t id=42;
    std::cout<<"run,payload_bytes,iterations,mode,mean_ns\n";
    for(size_t n:{size_t(0),size_t(256),size_t(65536),size_t(1048576),size_t(10485760)}){
        Octets payload(n,0x5a),fresh,reuse;const std::array<ReadField,2> fields{&id,&payload};
        auto a=[&]{return plan.serialize(fields.data(),fields.size(),o,fresh);};
        auto b=[&]{return plan.serialize(fields.data(),fields.size(),w,reuse);};
        check(a()&&b()&&fresh==reuse);
        const size_t iterations=n<=256?100000:n<=65536?1000:n<=1048576?100:20;
        for(int run=0;run<7;++run)for(int i=0;i<2;++i){const bool use=(run+i)%2;const double ns=use?measure(iterations,b):measure(iterations,a);check(fresh==reuse);std::cout<<run<<','<<n<<','<<iterations<<','<<(use?"workspace":"default")<<','<<ns<<'\n';}
    }
}
