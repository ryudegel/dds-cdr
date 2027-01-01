// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <array>
#include <chrono>
#include <iostream>
#include <map>
#include <algorithm>
using namespace dds::serialization;
constexpr size_t N=64, iterations=10000;
using Static=std::array<uint32_t,N>;
using Dynamic=std::map<uint32_t,uint32_t>;
using Views=std::array<ReadField,N>;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
ReadField sg(const Static& s,uint32_t id) {return &s.at(id);}
WriteField se(Static& s,uint32_t id) {return &s.at(id);}
ReadField dg(const Dynamic& d,uint32_t id) {return &d.at(id);}
WriteField de(Dynamic& d,uint32_t id) {return &d.at(id);}
Views bind(const Static& s) {Views v;for(size_t i=0;i<N;++i)v[i]=&s[i];return v;}
Views bind(const Dynamic& d) {Views v;for(size_t i=0;i<N;++i)v[i]=&d.at(static_cast<uint32_t>(i));return v;}
int main() {
    std::vector<Member> fields;std::vector<SlotDescriptor> layout;Static s{};Dynamic d;
    for(uint32_t i=0;i<N;++i){fields.push_back({i,Kind::U32,0});layout.push_back({i,Kind::U32});s[i]=i*17;d[i]=s[i];}
    const TypedSerializationPlan<Static> sp(SerializationSchema(fields),{sg,se});
    const TypedSerializationPlan<Dynamic> dp(SerializationSchema(fields),{dg,de});
    const SlotSerializationPlan slots{SerializationSchema(fields),layout};const auto sv=bind(s),dv=bind(d);
    Options o;Octets reference,out;size_t expected=0,size=0;CHECK(sp.serialize(s,o,reference));CHECK(dp.serialize(d,o,out));CHECK(out==reference);CHECK(slots.serialize(sv.data(),sv.size(),o,out));CHECK(out==reference);CHECK(slots.serialize(dv.data(),dv.size(),o,out));CHECK(out==reference);CHECK(sp.serialized_size(s,o,expected));CHECK(expected==reference.size());
    const char* names[]={"static_callback","static_prebound","static_bind_each","map_callback","map_prebound","map_bind_each"};
    std::cout<<"run,operation,path,iterations,ns_per_op,checksum\n";
    for(int op=0;op<2;++op) for(int run=0;run<5;++run) for(int order=0;order<6;++order) {
        const int path=(order+run)%6;
        auto once=[&]() {
            if(op==0){switch(path){case 0:return sp.serialized_size(s,o,size);case 1:return slots.serialized_size(sv.data(),sv.size(),o,size);case 2:{auto v=bind(s);return slots.serialized_size(v.data(),v.size(),o,size);}case 3:return dp.serialized_size(d,o,size);case 4:return slots.serialized_size(dv.data(),dv.size(),o,size);default:{auto v=bind(d);return slots.serialized_size(v.data(),v.size(),o,size);}}}
            switch(path){case 0:return sp.serialize(s,o,out);case 1:return slots.serialize(sv.data(),sv.size(),o,out);case 2:{auto v=bind(s);return slots.serialize(v.data(),v.size(),o,out);}case 3:return dp.serialize(d,o,out);case 4:return slots.serialize(dv.data(),dv.size(),o,out);default:{auto v=bind(d);return slots.serialize(v.data(),v.size(),o,out);}}
        };
        for(size_t i=0;i<500;++i)CHECK(once());
        uint64_t sum=0;const auto start=std::chrono::steady_clock::now();
        for(size_t i=0;i<iterations;++i){CHECK(once());sum+=op==0?size:out.size();}
        const auto stop=std::chrono::steady_clock::now();
        CHECK(sum==iterations*expected);if(op==1)CHECK(out==reference);
        std::cout<<run<<','<<(op==0?"size":"serialize")<<','<<names[path]<<','<<iterations<<','<<std::chrono::duration<double,std::nano>(stop-start).count()/iterations<<','<<sum<<'\n';
    }
}
