// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <new>
#include <vector>
// Count ordinary C++ allocations on the benchmark thread only.
static thread_local bool track_alloc=false;
static thread_local size_t alloc_count=0;
void* operator new(size_t n){
    if(track_alloc)++alloc_count;
    if(void* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,size_t) noexcept {std::free(p);}
using namespace dds::cdr;
using Clock=std::chrono::steady_clock;
struct Payload {std::vector<uint8_t> bytes;};
static bool body(CdrBuffer& b,void* p){
    auto& v=static_cast<Payload*>(p)->bytes;
    return b.write_bytes(v.data(),v.size());
}
static BodyCodec volatile indirect=body;
static bool nested(CdrBuffer& b,void* p){
    return AggregateCodec::write(b,Extensibility::FINAL,indirect,p);
}
static void check(bool ok){if(!ok)std::abort();}
int main(){
    // Batch timer calibration: report clock overhead without subtracting noisy samples.
    double timer_ns=0;
    for(size_t i=0;i<20000;++i){
        const auto a=Clock::now(),z=Clock::now();
        timer_ns+=std::chrono::duration<double,std::nano>(z-a).count();
    }
    std::cout<<"timer_pair_mean_ns="<<timer_ns/20000<<"\n";
    constexpr size_t iterations=20000;
    for(size_t n:{64u,256u,1024u,2048u,4096u,16384u,65536u}){
        Payload input{std::vector<uint8_t>(n,42)},output{std::vector<uint8_t>(n)};
        std::vector<double> samples[8];
        for(auto& s:samples)s.reserve(iterations);
        size_t allocations[8]={};
        CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
        for(size_t i=0;i<iterations+1000;++i){
            for(size_t j=0;j<8;++j){
                const size_t mode=(j+i)%8;
                check(b.load(mode>=5?input.bytes.data():nullptr,mode>=5?n:0));
                alloc_count=0;track_alloc=true;
                const auto start=Clock::now();
                bool ok=false;
                switch(mode){
                case 0:ok=b.write_bytes(input.bytes.data(),n);break;
                case 1:{CdrBuffer::WriteTransaction tx(b);ok=tx.valid()&&tx.commit(b.write_bytes(input.bytes.data(),n));break;}
                case 2:ok=indirect(b,&input);break;
                case 3:ok=AggregateCodec::write(b,Extensibility::FINAL,indirect,&input);break;
                case 4:ok=AggregateCodec::write(b,Extensibility::FINAL,nested,&input);break;
                case 5:ok=b.read_bytes(output.bytes.data(),n);break;
                case 6:{CdrBuffer::ReadTransaction tx(b);ok=tx.commit(b.read_bytes(output.bytes.data(),n));break;}
                case 7:ok=b.decode_atomic(output,[n](CdrBuffer& buf,Payload& dst){dst.bytes.resize(n);return buf.read_bytes(dst.bytes.data(),n);});break;
                }
                const auto end=Clock::now();
                track_alloc=false;if(i>=1000)allocations[mode]+=alloc_count;
                check(ok&&b.position()==n);
                if(mode<5)check(b.bytes()==input.bytes);else check(output.bytes==input.bytes);
                if(i>=1000)samples[mode].push_back(std::chrono::duration<double,std::nano>(end-start).count());
            }
        }
        const char* names[]={"A_direct","B_transaction","C_callback","D_combined","E_nested","R_direct","R_transaction","F_atomic"};
        for(size_t m=0;m<8;++m){
            auto& s=samples[m];std::sort(s.begin(),s.end());
            std::cout<<"bytes="<<n<<" mode="<<names[m]<<" mean_ns="<<std::accumulate(s.begin(),s.end(),0.0)/s.size()
                <<" p50_ns="<<s[s.size()/2]<<" p99_ns="<<s[(s.size()*99)/100-1]
                <<" p999_ns="<<s[(s.size()*999)/1000-1]<<" max_ns="<<s.back()<<" alloc_per_op="<<double(allocations[m])/iterations<<" samples="<<s.size()<<"\n";
        }
    }
    // Compare scalar direct, scalar callback, and bulk on identical uint64 data.
    auto scalar=[](CdrBuffer& b,void* p){return b.write_scalar(p,8);};
    BodyCodec volatile call=scalar;
    for(size_t n:{64u,256u,1024u,2048u,4096u,16384u,65536u}){
        std::vector<uint64_t> values(n/8,0x1122334455667788ULL);
        double elapsed[3]={};size_t allocs[3]={};
        constexpr size_t repeats=2000;
        for(size_t i=0;i<repeats+100;++i){
            for(size_t j=0;j<3;++j){
                size_t m=(i+j)%3;
                CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
                alloc_count=0;track_alloc=true;
                auto start=Clock::now();
                bool ok=true;
                if(m==2)ok=b.write_array(values.data(),values.size(),8);
                else for(auto& v:values){
                    if(!(m==0?b.write_scalar(&v,8):call(b,&v))){ok=false;break;}
                }
                auto end=Clock::now();track_alloc=false;
                check(ok&&b.position()==n);
                if(i>=100){elapsed[m]+=std::chrono::duration<double,std::nano>(end-start).count();allocs[m]+=alloc_count;}
                check(b.seek(0));
                std::vector<uint64_t> decoded(values.size());
                check(b.read_array(decoded.data(),decoded.size(),8)&&decoded==values);
            }
        }
        const char* names[]={"scalar_direct","scalar_callback","bulk"};
        for(size_t m=0;m<3;++m)
            std::cout<<"array_bytes="<<n<<" mode="<<names[m]<<" mean_ns="<<elapsed[m]/repeats
                <<" alloc_per_op="<<double(allocs[m])/repeats<<" samples="<<repeats<<"\n";
    }
    // Large payloads: bounded total traffic, both wire byte orders.
    for(size_t n:{131072u,262144u,524288u,1048576u,2097152u,4194304u,8388608u,16777216u,33554432u,67108864u}){
        const size_t repeats=std::max<size_t>(3,134217728u/n);
        std::vector<uint64_t> values(n/8,0x1122334455667788ULL),decoded(n/8);
        for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
            double enc=0,dec=0;size_t ea=0,da=0;
            for(size_t i=0;i<repeats+1;++i){
                CdrBuffer b(CdrVersion::XCDR2,endian);
                alloc_count=0;track_alloc=true;
                auto a=Clock::now();
                bool ok=b.write_array(values.data(),values.size(),8);
                auto z=Clock::now();track_alloc=false;
                if(i){enc+=std::chrono::duration<double,std::nano>(z-a).count();ea+=alloc_count;}
                check(ok&&b.position()==n&&b.seek(0));
                alloc_count=0;track_alloc=true;a=Clock::now();
                ok=b.read_array(decoded.data(),decoded.size(),8);
                z=Clock::now();track_alloc=false;
                if(i){dec+=std::chrono::duration<double,std::nano>(z-a).count();da+=alloc_count;}
                check(ok&&b.position()==n&&decoded==values);
            }
            std::cout<<"large_bytes="<<n<<" endian="<<(endian==Endianness::LITTLE?"LE":"BE")
                <<" encode_mean_ns="<<enc/repeats<<" decode_mean_ns="<<dec/repeats
                <<" encode_alloc="<<double(ea)/repeats<<" decode_alloc="<<double(da)/repeats<<" samples="<<repeats<<"\n";
        }
    }
}
