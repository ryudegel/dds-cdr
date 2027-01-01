// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
using Clock=std::chrono::steady_clock;
template<class Op>
static double median_ns(size_t iterations,Op&& op){
    std::array<double,3> samples{};
    op();
    for(auto& x:samples){
        const auto start=Clock::now();
        for(size_t i=0;i<iterations;++i)op();
        x=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/iterations;
    }
    std::sort(samples.begin(),samples.end());return samples[1];
}
int main(){
    const uint16_t one=1;const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    std::cout<<"kind,version,order,width,bytes,prefix,reuse,iterations,median_ns\n";
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(bool le:{true,false})
    for(size_t w:{size_t(2),size_t(4),size_t(8),size_t(16)})
    for(size_t len:{size_t(128),size_t(512),size_t(528),size_t(4096),size_t(16368),size_t(16384),size_t(131072),size_t(8388608)}){
        const auto e=le?Endianness::LITTLE:Endianness::BIG;
        const size_t n=len/w;
        // Use longer batches at both ends of the size range. Two large
        // iterations are too sensitive to scheduling and memory placement.
        const size_t iterations=len==128?size_t(100000):std::max(size_t(16),std::min(size_t(2000),size_t(16*1024*1024)/len));
        std::vector<uint8_t> source(len+1);
        for(size_t i=0;i<source.size();++i)source[i]=static_cast<uint8_t>((i*17+3)%251);
        for(size_t prefix:{size_t(0),size_t(1)})
        for(bool reuse:{false,true}){
            CdrBuffer b(v,e,len+16);
            const size_t a=std::min(w,v==CdrVersion::XCDR1?size_t(8):size_t(4));
            std::vector<uint8_t> expected(prefix? a:0,0);
            if(prefix)expected[0]=0x91;
            for(size_t i=0;i<n;++i)for(size_t j=0;j<w;++j)
                expected.push_back(source[1+i*w+(le==host_le?j:w-1-j)]);
            if(reuse)check(b.reserve_output(expected.size()));
            const uint8_t first=0x91;
            auto write=[&](){
                check(reuse?b.reset_output():b.release_storage());
                check(b.write_bytes(&first,prefix)&&b.write_array(source.data()+1,n,w));
            };
            write();check(b.bytes()==expected);
            const auto ns=median_ns(iterations,write);check(b.bytes()==expected);
            std::cout<<"write,"<<int(v)<<','<<int(e)<<','<<w<<','<<len<<','<<prefix<<','<<reuse<<','<<iterations<<','<<ns<<'\n';
        }
        if(len!=128&&len!=131072&&len!=8388608)continue;
        CdrBuffer b(v,e,len+16);
        check(ValueCodec::write_primitive_sequence(b,source.data()+1,n,w,n));
        const auto wire=b.bytes();check(b.borrow_input(wire.data(),wire.size()));
        // 0=fresh, 1=live size reused, 2=cleared capacity reused.
        for(int reuse:{0,1,2}){
            std::vector<uint8_t> out;
            if(reuse)out.reserve(len);
            auto read=[&](){
                if(!reuse)std::vector<uint8_t>().swap(out);
                else if(reuse==2)out.clear();
                check(b.borrow_input(wire.data(),wire.size())&&ValueCodec::read_primitive_sequence(b,out,w,n)&&b.remaining()==0);
            };
            read();check(std::equal(out.begin(),out.end(),source.begin()+1,source.end()));
            const auto ns=median_ns(iterations,read);
            check(std::equal(out.begin(),out.end(),source.begin()+1,source.end()));
            std::cout<<"sequence,"<<int(v)<<','<<int(e)<<','<<w<<','<<len<<",0,"<<reuse<<','<<iterations<<','<<ns<<'\n';
        }
    }
}
