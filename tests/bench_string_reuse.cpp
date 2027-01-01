// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
template<class Op>static double median_ns(size_t iterations,Op&& op){
    std::array<double,3> samples{};
    op();
    for(auto& s:samples){
        const auto start=std::chrono::steady_clock::now();
        for(size_t i=0;i<iterations;++i)op();
        s=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/iterations;
    }
    std::sort(samples.begin(),samples.end());return samples[1];
}
template<class String,class Write,class Read>static void measure(CdrVersion version,Endianness endian,const String& source,unsigned kind,Write write,Read read){
    CdrBuffer b(version,endian);
    check(write(b,source,source.size()));
    const auto wire=b.bytes();
    const size_t bytes=source.size()*sizeof(typename String::value_type);
    const size_t iterations=std::max(size_t(8),std::min(size_t(100000),size_t(16*1024*1024)/bytes));
    for(int mode:{0,1,2}){
        String out;
        if(mode)out.reserve(source.size()+32);
        auto op=[&](){
            if(mode==0)String().swap(out);
            else if(mode==2)out.clear();
            check(b.borrow_input(wire.data(),wire.size())&&read(b,out,source.size())&&b.remaining()==0);
        };
        op();check(out==source);
        const double ns=median_ns(iterations,op);check(out==source);
        std::cout<<"string,"<<int(version)<<','<<int(endian)<<','<<kind<<','<<bytes<<','<<mode<<','<<iterations<<','<<ns<<'\n';
    }
}
int main(){
    std::cout<<"kind,version,order,string_kind,bytes,mode,iterations,median_ns\n";
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t bytes:{size_t(128),size_t(131072),size_t(8388608)}){
        std::string narrow(bytes,'A');
        std::u16string wide(bytes/2,u'B');
        // Valid mixed ASCII/non-ASCII, including a surrogate pair.
        narrow[0]=static_cast<char>(0xc2);narrow[1]=static_cast<char>(0xa9);
        wide[0]=0xd800;wide[1]=0xdc00;
        measure(version,endian,narrow,0,ValueCodec::write_string,ValueCodec::read_string);
        measure(version,endian,wide,1,ValueCodec::write_wstring,ValueCodec::read_wstring);
    }
}
