// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Field {uint32_t tag;std::string value;};
using Sample=std::vector<Field>;
static bool encode(CdrBuffer& b,void* ctx){
    const auto& fields=*static_cast<const Sample*>(ctx);
    const auto n=static_cast<uint32_t>(fields.size());
    if(!b.write_scalar(&n,4))return false;
    for(const auto& f:fields)
        if(!b.write_scalar(&f.tag,4)||!ValueCodec::write_string(b,f.value,f.value.size()))return false;
    return true;
}
static bool measure(CdrVersion v,const Sample& fields,uint32_t& length){
    // Both paths start at a 4-aligned body; this workload's largest
    // alignment is 4. XCDR1 extended header is forced by member id.
    CdrSizeCalculator size(v);
    if(!size.scalar(4))return false;
    for(const auto& f:fields)
        if(!size.scalar(4)||!size.string(f.value.size()))return false;
    if(size.size()>UINT32_MAX)return false;
    length=static_cast<uint32_t>(size.size());return true;
}
static void write(CdrBuffer& b,Sample& s,bool single){
    check(b.reset_output());
    if(single)check(AggregateCodec::write_mutable_member_sized(b,0x12345,true,encode,&s));
    else{
        uint32_t length=0;
        check(measure(b.version(),s,length));
        check(AggregateCodec::write_mutable_member(b,0x12345,true,length,encode,&s));
    }
}
static double run(CdrBuffer& b,Sample& s,bool single,bool reuse,size_t iterations){
    using Clock=std::chrono::steady_clock;
    const auto start=Clock::now();
    size_t bytes=0;
    for(size_t i=0;i<iterations;++i){
        if(!reuse)check(b.release_storage());
        write(b,s,single);
        bytes+=b.position();
    }
    check(bytes>0);
    return std::chrono::duration<double,std::nano>(Clock::now()-start).count()/static_cast<double>(iterations);
}
int main(){
    std::cout<<"version,endian,fields,string_bytes,wire_bytes,reuse,iterations,two_pass_ns,single_pass_ns\n";
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(size_t count:{size_t(1),size_t(32),size_t(1024)})
    for(size_t length:{size_t(8),size_t(128),size_t(8192)}){
        Sample s; s.reserve(count);
        for(size_t i=0;i<count;++i)s.push_back({static_cast<uint32_t>(i),std::string(length,static_cast<char>('A'+i%26))});
        CdrBuffer a(v,e),b(v,e);
        write(a,s,false);write(b,s,true);
        check(a.bytes()==b.bytes());
        const size_t wire=a.position();
        const size_t iterations=std::max(size_t(4),std::min(size_t(10000),size_t(16*1024*1024)/wire));
        for(bool reuse:{false,true}){
            std::vector<double> old_times,new_times;
            for(unsigned round=0;round<3;++round){
                if(round%2==0){
                    old_times.push_back(run(a,s,false,reuse,iterations));
                    new_times.push_back(run(b,s,true,reuse,iterations));
                }else{
                    new_times.push_back(run(b,s,true,reuse,iterations));
                    old_times.push_back(run(a,s,false,reuse,iterations));
                }
                check(a.bytes()==b.bytes());
            }
            std::sort(old_times.begin(),old_times.end());
            std::sort(new_times.begin(),new_times.end());
            std::cout<<static_cast<int>(v)<<','<<static_cast<int>(e)<<','<<count<<','<<length<<','<<wire<<','<<reuse<<','<<iterations<<','<<old_times[1]<<','<<new_times[1]<<'\n';
        }
    }
}
