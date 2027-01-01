// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <dds/cdr/Encapsulation.h>
#include <array>
#include <chrono>
#include <iostream>
using namespace dds::serialization;
namespace cdr = dds::cdr;
using Clock=std::chrono::steady_clock;
void check(bool ok){if(!ok)throw std::runtime_error("layer benchmark validation failed");}
template<size_t N> using Sample=std::array<uint32_t,N>;
template<size_t N> ReadField get(const Sample<N>& s,uint32_t id){return &s[id];}
template<size_t N> WriteField edit(Sample<N>& s,uint32_t id){return &s[id];}
template<size_t N> std::array<ReadField,N> bind(const Sample<N>& s){std::array<ReadField,N> a;for(size_t i=0;i<N;++i)a[i]=&s[i];return a;}
template<size_t N> bool raw(cdr::CdrBuffer& b,const Sample<N>& s,Octets& out){
    if(!cdr::write_encapsulation(b,cdr::Encoding::PLAIN,cdr::WireContext::RTPS))return false;
    for(const auto& v:s)if(!b.write_scalar(&v,4))return false;
    return cdr::finish_rtps_encapsulation(b)&&b.exchange_output(out);
}
template<size_t N> void run(){
    std::vector<Member> members;std::vector<SlotDescriptor> layout;Sample<N> s{};
    for(uint32_t i=0;i<N;++i){members.push_back({i,Kind::U32,0});layout.push_back({i,Kind::U32});s[i]=i*17u+3u;}
    const SlotSerializationPlan slots{SerializationSchema(members),layout};
    const TypedSerializationPlan<Sample<N>> typed{SerializationSchema(members),{get<N>,edit<N>}};
    const auto views=bind(s);Options o;SerializationWorkspace w(o);cdr::CdrBuffer reused(o.version,o.endian,o.sample_limit);
    Octets ref;{cdr::CdrBuffer b(o.version,o.endian,o.sample_limit);check(raw(b,s,ref));}
    std::array<Octets,7> outputs;
    const char* names[]={"core_fresh","core_reuse","typed_fresh","typed_reuse","slot_prebound_fresh","slot_prebound_reuse","slot_bind_each_fresh"};
    const size_t iterations=N==1?100000:20000;
    for(int r=0;r<7;++r)for(int i=0;i<7;++i){const int k=(r+i)%7;auto& out=outputs[k];
        auto once=[&](){switch(k){
        case 0:{cdr::CdrBuffer b(o.version,o.endian,o.sample_limit);return raw(b,s,out);}
        case 1:return reused.reset_output()&&raw(reused,s,out);
        case 2:return typed.serialize(s,o,out);
        case 3:return typed.serialize(s,w,out);
        case 4:return slots.serialize(views.data(),views.size(),o,out);
        case 5:return slots.serialize(views.data(),views.size(),w,out);
        default:{const auto a=bind(s);return slots.serialize(a.data(),a.size(),o,out);}
        }};
        for(size_t j=0;j<500;++j)check(once());
        check(out==ref);
        uint64_t sum=0;auto start=Clock::now();for(size_t j=0;j<iterations;++j){check(once());sum+=out.size();}auto stop=Clock::now();
        check(out==ref&&sum==iterations*ref.size());
        std::cout<<r<<','<<N<<','<<ref.size()<<','<<iterations<<','<<names[k]<<','<<std::chrono::duration<double,std::nano>(stop-start).count()/iterations<<'\n';
    }
}
int main(){std::cout<<"run,members,wire_bytes,iterations,path,mean_ns\n";run<1>();run<16>();run<64>();}
