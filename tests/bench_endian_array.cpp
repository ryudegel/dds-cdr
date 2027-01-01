// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace dds::cdr;
namespace {
using Clock=std::chrono::steady_clock;
void check(bool ok){if(!ok)std::abort();}

template<class Op>
double median_ns(size_t iterations,Op&& op){
    std::array<double,7> batch{};
    for(auto& ns:batch){
        const auto begin=Clock::now();
        for(size_t i=0;i<iterations;++i)op();
        ns=std::chrono::duration<double,std::nano>(Clock::now()-begin).count()/iterations;
    }
    std::sort(batch.begin(),batch.end());
    return batch[batch.size()/2];
}
void run(CdrVersion v,Endianness e,bool wire_le,bool host_le,size_t bytes,size_t width){
    const size_t count=bytes/width;
    std::vector<uint8_t> source(bytes+1),out(bytes+1),wire(bytes+1);
    for(size_t i=0;i<bytes;++i)source[i+1]=static_cast<uint8_t>((17*i+3)%251);
    for(size_t i=0;i<count;++i)for(size_t j=0;j<width;++j)
        wire[1+i*width+j]=source[1+i*width+(host_le==wire_le?j:width-1-j)];
    CdrBuffer writer(v,e,bytes),reader(v,e,bytes);
    check(writer.reserve_output(bytes)&&reader.borrow_input(wire.data()+1,bytes));
    const auto write=[&]{check(writer.reset_output()&&writer.write_array(source.data()+1,count,width));};
    const auto read=[&]{check(reader.seek(0)&&reader.read_array(out.data()+1,count,width));};
    write();read();
    check(std::equal(writer.bytes().begin(),writer.bytes().end(),wire.data()+1)&&out==source);
    const size_t iterations=std::max(size_t(8),std::min(size_t(10000),size_t(8*1024*1024)/bytes));
    const auto write_time=median_ns(iterations,write);
    const auto read_time=median_ns(iterations,read);
    check(std::equal(writer.bytes().begin(),writer.bytes().end(),wire.data()+1)&&out==source);
    std::cout<<(v==CdrVersion::XCDR1?1:2)<<','<<(wire_le?"LE":"BE")<<','<<width<<','<<bytes<<','<<iterations<<','<<write_time<<','<<read_time<<'\n';
}
}
int main(){
    const uint16_t one=1;
    const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    std::cout<<"xcdr,wire,width,bytes,batch_iters,write_median_ns,read_median_ns\n";
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(bool le:{true,false})
    for(size_t w:{size_t(2),size_t(4),size_t(8),size_t(16)})
    for(size_t n:{size_t(128),size_t(131072),size_t(8388608)})
        run(v,le?Endianness::LITTLE:Endianness::BIG,le,host_le,n,w);
}
