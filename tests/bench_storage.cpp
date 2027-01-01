// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Encapsulation.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>

using namespace dds::cdr;
using Clock=std::chrono::steady_clock;
static void check(bool ok){if(!ok)std::abort();}
struct Payload {std::vector<uint64_t>* values;};
static bool encode_body(CdrBuffer& b,void* p){
    const auto& a=*static_cast<Payload*>(p)->values;
    return b.write_array(a.data(),a.size(),sizeof(uint64_t));
}
static bool decode_body(CdrBuffer& b,void* p){
    auto& a=*static_cast<Payload*>(p)->values;
    return b.read_array(a.data(),a.size(),sizeof(uint64_t));
}
static bool encode(CdrBuffer& b,Payload& p){
    return write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS)&&
        AggregateCodec::write(b,Extensibility::FINAL,encode_body,&p)&&finish_rtps_encapsulation(b);
}
static bool decode(CdrBuffer& b,Payload& p){
    Encapsulation header;
    return read_encapsulation(b,WireContext::RTPS,header)&&
        header.encoding==Encoding::PLAIN&&AggregateCodec::read(b,Extensibility::FINAL,decode_body,&p)&&
        b.remaining()==0;
}
int main(){
    // Timings include binding/loading or reset, encapsulation, and actual fixed
    // primitive-array codec work. Construction/destruction, reserve and validation
    // are outside the timed interval. This is not a product adapter benchmark.
    constexpr size_t MiB=1024u*1024u;
    constexpr size_t limit=64u*MiB+64u;
    constexpr size_t modes=5;
    const char* names[modes]={"read_owned_fresh","read_owned_reuse","read_borrowed",
                             "write_fresh","write_reuse"};
    std::cout<<std::fixed<<std::setprecision(3);
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t n:{size_t(64),size_t(2048),size_t(65536),size_t(131072),MiB,8*MiB,32*MiB,64*MiB}){
        std::vector<uint64_t> source(n/8),dest(n/8);
        for(size_t i=0;i<source.size();++i)
            source[i]=0x0123456789abcdefULL^(static_cast<uint64_t>(i)*0x9e3779b97f4a7c15ULL);
        Payload src{&source},dst{&dest};
        CdrBuffer fixture(version,endian,limit);
        check(encode(fixture,src));
        const auto& wire=fixture.bytes();
        CdrBuffer owned(version,endian,limit),borrowed(version,endian,limit),writer(version,endian,limit);
        check(owned.reserve_output(wire.size())&&writer.reserve_output(wire.size()));
        const auto owned_capacity=owned.bytes().capacity(),writer_capacity=writer.bytes().capacity();
        const size_t samples=std::max<size_t>(7,std::min<size_t>(3000,32*MiB/n));
        std::array<std::vector<double>,modes> times;
        for(auto& t:times)t.reserve(samples);
        for(size_t i=0;i<samples+3;++i){
            // Rotate mode order to reduce systematic ordering/cache bias.
            for(size_t j=0;j<modes;++j){
                const size_t mode=(i+j)%modes;
                CdrBuffer fresh(version,endian,limit);
                CdrBuffer& b=mode==1?owned:mode==2?borrowed:mode==4?writer:fresh;
                const auto start=Clock::now();
                bool ok=false;
                switch(mode){
                    case 0: case 1: ok=b.load(wire.data(),wire.size())&&decode(b,dst);break;
                    case 2: ok=b.borrow_input(wire.data(),wire.size())&&decode(b,dst);break;
                    case 3: case 4: ok=b.reset_output()&&encode(b,src);break;
                    default: std::abort();
                }
                const auto end=Clock::now();
                check(ok);
                if(mode<3){
                    check(dest==source);
                    if(mode==2)check(b.input_data()==wire.data()&&b.is_borrowed()&&b.bytes().capacity()==0);
                    if(mode==1)check(b.bytes().capacity()==owned_capacity);
                }else{
                    check(b.bytes()==wire);
                    if(mode==4)check(b.bytes().capacity()==writer_capacity);
                }
                if(i>=3)times[mode].push_back(std::chrono::duration<double,std::nano>(end-start).count());
            }
        }
        for(size_t mode=0;mode<modes;++mode){
            auto& t=times[mode];
            std::sort(t.begin(),t.end());
            const double mean=std::accumulate(t.begin(),t.end(),0.0)/t.size();
            const double median=t.size()%2?t[t.size()/2]:(t[t.size()/2-1]+t[t.size()/2])*0.5;
            std::cout<<"storage payload_bytes="<<n<<" wire_bytes="<<wire.size()
                     <<" version="<<(version==CdrVersion::XCDR1?"XCDR1":"XCDR2")
                     <<" endian="<<(endian==Endianness::LITTLE?"LE":"BE")
                     <<" mode="<<names[mode]<<" samples="<<t.size()
                     <<" mean_ns="<<mean<<" median_ns="<<median<<" max_ns="<<t.back();
            if(t.size()>=1000)std::cout<<" p99_ns="<<t[(t.size()*99+99)/100-1];
            std::cout<<'\n';
        }
        std::cout<<"storage_capacity payload_bytes="<<n<<" owned="<<owned_capacity
                 <<" borrowed="<<borrowed.bytes().capacity()<<" writer="<<writer_capacity<<'\n';
    }
}
