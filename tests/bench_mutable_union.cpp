// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace dds::cdr;
namespace {
constexpr uint32_t tag=7;
constexpr uint64_t payload=0x123456789abcdef0ULL;
void check(bool ok){if(!ok)std::abort();}
bool put_tag(CdrBuffer& b,void*){return b.write_scalar(&tag,4);}
bool put_payload(CdrBuffer& b,void*){return b.write_scalar(&payload,8);}
bool get_tag(CdrBuffer& b,void*){
    uint32_t x=0;return b.read_scalar(&x,4)&&x==tag;
}
bool get_payload(CdrBuffer& b,void*){
    uint64_t x=0;return b.read_scalar(&x,8)&&x==payload;
}
bool select(void*,uint32_t& id,BodyCodec& fn){id=5;fn=get_payload;return true;}
void bench(CdrVersion v,Endianness e,unsigned extra,bool reversed){
    CdrBuffer encoded(v,e),decoder(v,e);
    const bool v2=v==CdrVersion::XCDR2;
    size_t header=0;
    if(v2)check(Xcdr2Codec::begin_delimited(encoded,header));
    for(unsigned i=0;i<extra;++i)
        check(AggregateCodec::write_mutable_member(encoded,10+i,false,4,put_tag,nullptr));
    const auto tag_member=[&]{check(AggregateCodec::write_mutable_member(encoded,0,true,4,put_tag,nullptr));};
    const auto branch_member=[&]{check(AggregateCodec::write_mutable_member(encoded,5,true,8,put_payload,nullptr));};
    if(reversed){branch_member();tag_member();}else{tag_member();branch_member();}
    if(v2)check(Xcdr2Codec::end_delimited(encoded,header));else check(Xcdr1Codec::write_sentinel(encoded));
    const auto& bytes=encoded.bytes();
    const auto read=[&]{
        check(decoder.borrow_input(bytes.data(),bytes.size()));
        check(AggregateCodec::read_mutable_union(decoder,get_tag,select,nullptr)&&decoder.remaining()==0);
    };
    for(unsigned i=0;i<2000;++i)read();
    constexpr unsigned iterations=20000;
    std::array<double,7> samples{};
    for(auto& ns:samples){
        const auto start=std::chrono::steady_clock::now();
        for(unsigned i=0;i<iterations;++i)read();
        ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/iterations;
    }
    std::sort(samples.begin(),samples.end());
    std::cout<<"union_bench,"<<(v2?2:1)<<','<<(e==Endianness::LITTLE?"LE":"BE")<<','
             <<extra+2<<','<<(reversed?"reverse":"canonical")<<','<<bytes.size()<<','
             <<samples.front()<<','<<samples[3]<<','<<samples.back()<<'\n';
    check(decoder.reset_output());
}
}
int main(){
    std::cout<<"case,xcdr,endian,members,order,bytes,min_ns,median_ns,max_ns\n";
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(unsigned extra:{0u,6u,14u})for(bool reversed:{false,true})bench(v,e,extra,reversed);
}
