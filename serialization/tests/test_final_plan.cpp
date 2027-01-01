// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/FinalPlan.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <map>
#include <variant>
#include <iostream>
#include <stdexcept>
#include <new>
using namespace dds::serialization;
using namespace dds::cdr;
using Bytes = std::vector<uint8_t>;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
struct Sample { uint32_t id=0; uint64_t stamp=0; std::string text; Bytes payload; };
using Dynamic = std::map<uint32_t,std::variant<uint32_t,uint64_t,std::string,Bytes>>;
template<class T> auto field(T* p,uint32_t id) -> std::conditional_t<std::is_const_v<T>,const void*,void*> {
    switch(id) { case 1:return &p->id; case 2:return &p->stamp; case 3:return &p->text; case 4:return &p->payload; default:return nullptr; }
}
const Access sa{[](const void* p,uint32_t id){return field(static_cast<const Sample*>(p),id);},[](void* p,uint32_t id){return field(static_cast<Sample*>(p),id);}};
const Access da{[](const void* p,uint32_t id){return std::visit([](const auto& x)->const void*{return &x;},static_cast<const Dynamic*>(p)->at(id));},[](void* p,uint32_t id){return std::visit([](auto& x)->void*{return &x;},static_cast<Dynamic*>(p)->at(id));}};
Dynamic dynamic(const Sample& s) {return {{1,s.id},{2,s.stamp},{3,s.text},{4,s.payload}};}
int main() {
    const FinalPlan plan({{1,Kind::U32,0},{2,Kind::U64,0},{3,Kind::String,128},{4,Kind::Octets,16u*1024u*1024u}});
    const FinalPlan single({{1,Kind::U32,0}});
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2}) for(auto e:{Endianness::LITTLE,Endianness::BIG}) {
        Options o; o.version=v; o.endian=e;
        Sample small; small.id=0x01020304u; Bytes wire;
        CHECK(single.serialize(&small,sa,o,wire));
        const uint8_t rep=v==CdrVersion::XCDR1?0:6;
        const Bytes golden=e==Endianness::LITTLE?Bytes{0,uint8_t(rep+1),0,0,4,3,2,1}:Bytes{0,rep,0,0,1,2,3,4};
        CHECK(wire==golden);
        for(size_t n:{size_t(0),size_t(65536),size_t(1048576),size_t(10485760)}) {
            Sample s{0x01020304u,0x0102030405060708ull,u8"한글 English",Bytes(n,0x5a)};
            auto d=dynamic(s); Bytes a,b; size_t count=0;
            CHECK(plan.serialize(&s,sa,o,a)); CHECK(plan.serialize(&d,da,o,b)); CHECK(a==b);
            CHECK(plan.serialized_size(&s,sa,o,count)); CHECK(count==a.size());
            CdrBuffer raw(v,e);
            CHECK(write_encapsulation(raw,Encoding::PLAIN,WireContext::RTPS));
            CHECK(raw.write_scalar(&s.id,4)); CHECK(raw.write_scalar(&s.stamp,8));
            CHECK(ValueCodec::write_string(raw,s.text,128)); CHECK(ValueCodec::write_primitive_sequence(raw,s.payload.data(),n,1,16u*1024u*1024u));
            CHECK(finish_rtps_encapsulation(raw)); CHECK(raw.bytes()==a);
            Sample out; CHECK(plan.deserialize(out,sa,o,Trust::Untrusted,a.data(),a.size(),[]{return Sample{};}));
            CHECK(out.id==s.id && out.stamp==s.stamp && out.text==s.text && out.payload==s.payload);
            auto dout=dynamic(Sample{}); CHECK(plan.deserialize(dout,da,o,Trust::Untrusted,a.data(),a.size(),[]{return dynamic(Sample{});})); CHECK(dout==d);
            CHECK(!plan.deserialize(out,sa,o,Trust::Untrusted,a.data(),a.size()-4,[]{return Sample{};})); CHECK(out.id==s.id && out.payload==s.payload);
            Options limited=o; limited.work_budget=0;
            CHECK(!plan.deserialize(out,sa,limited,Trust::Untrusted,a.data(),a.size(),[]{return Sample{};})); CHECK(out.payload==s.payload);
            limited=o; limited.sample_limit=4; Bytes unchanged{7}; CHECK(!plan.serialize(&s,sa,limited,unchanged)); CHECK(unchanged==Bytes{7});
            bool threw=false;
            try {plan.deserialize(out,sa,o,Trust::Untrusted,a.data(),a.size(),[]()->Sample{throw std::bad_alloc();});} catch(const std::bad_alloc&) {threw=true;}
            CHECK(threw && out.payload==s.payload);
            std::cout<<"PASS version="<<int(v)<<" endian="<<int(e)<<" payload="<<n<<" wire="<<count<<'\n';
        }
        Sample bad{9,10,std::string(1,char(0xff)),{}}; Bytes a;
        CHECK(plan.serialize(&bad,sa,o,a)); Sample out{7,8,"keep",{1}};
        CHECK(!plan.deserialize(out,sa,o,Trust::Untrusted,a.data(),a.size(),[]{return Sample{};})); CHECK(out.id==7 && out.text=="keep" && out.payload==Bytes{1});
        CHECK(plan.deserialize(out,sa,o,Trust::Local,a.data(),a.size(),[]{return Sample{};})); CHECK(out.text==bad.text);
    }
    bool rejected=false; try {FinalPlan duplicate({{1,Kind::U32,0},{1,Kind::U64,0}});} catch(const std::invalid_argument&) {rejected=true;} CHECK(rejected);
    std::cout<<"PASS golden, size, dynamic/static, strict, budgets, rollback and factory bad_alloc\n";
}
