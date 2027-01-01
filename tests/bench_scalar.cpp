// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
template<class Op> static double median_ns(Op&& op){
    constexpr size_t iterations=100000;
    std::array<double,5> time{};
    op();
    for(auto& sample:time){
        auto start=std::chrono::steady_clock::now();
        for(size_t i=0;i<iterations;++i)op();
        sample=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/iterations;
    }
    std::sort(time.begin(),time.end());return time[2];
}
int main(){
    std::cout<<"scalar,version,order,width,prefix,mode,median_ns\n";
    const uint16_t one=1;const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t width:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)})
    for(size_t prefix:{size_t(0),size_t(1)}){
        CdrBuffer b(version,endian);
        std::array<uint8_t,17> src{},out{};
        for(size_t i=1;i<src.size();++i)src[i]=static_cast<uint8_t>(i*7);
        check(b.reserve_output(32));
        auto write=[&](){check(b.reset_output()&&b.write_bytes(src.data(),prefix)&&b.write_scalar(src.data()+1,width));};
        write();
        const auto expected=b.bytes();
        const size_t align=std::min(width,version==CdrVersion::XCDR1?size_t(8):size_t(4));
        const size_t offset=prefix?align:0;
        check(expected.size()==offset+width);
        for(size_t i=0;i<width;++i)check(expected[offset+i]==src[1+(host_le==(endian==Endianness::LITTLE)?i:width-1-i)]);
        const auto wn=median_ns(write);check(b.bytes()==expected);
        check(b.borrow_input(expected.data(),expected.size()));
        auto read=[&](){check(b.seek(prefix)&&b.read_scalar(out.data()+1,width));};
        const auto rn=median_ns(read);
        check(std::equal(out.begin()+1,out.begin()+1+width,src.begin()+1));
        for(auto mode:{0,1})std::cout<<"scalar,"<<int(version)<<','<<int(endian)<<','<<width<<','<<prefix<<','<<mode<<','<<(mode?rn:wn)<<'\n';
    }
}
