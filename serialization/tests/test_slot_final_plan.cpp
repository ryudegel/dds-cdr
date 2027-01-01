// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotFinalPlan.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <array>
#include <iostream>
#include <map>
#include <new>
using namespace dds::serialization;
using namespace dds::cdr;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
struct Sample { uint32_t id=0; uint64_t stamp=0; std::string text; Octets payload; };
using Dynamic = std::map<uint32_t,std::variant<uint32_t,uint64_t,std::string,Octets>>;
const std::vector<Member> fields{{5,Kind::U32,0},{17,Kind::U64,0},{100,Kind::String,128},{201,Kind::Octets,16u*1024u*1024u}};
const std::vector<SlotDescriptor> layout{{201,Kind::Octets},{100,Kind::String},{5,Kind::U32},{17,Kind::U64}};
std::array<ReadField,4> read_slots(const Sample& s) {return {&s.payload,&s.text,&s.id,&s.stamp};}
std::array<WriteField,4> write_slots(Sample& s) {return {&s.payload,&s.text,&s.id,&s.stamp};}
Dynamic dynamic(const Sample& s) {return {{5,s.id},{17,s.stamp},{100,s.text},{201,s.payload}};}
std::array<ReadField,4> dynamic_read(const Dynamic& d) {
    std::array<ReadField,4> a{};
    for(size_t i=0;i<a.size();++i) {auto it=d.find(layout[i].id);if(it!=d.end())a[i]=std::visit([](const auto& v)->ReadField{return &v;},it->second);}
    return a;
}
std::array<WriteField,4> dynamic_write(Dynamic& d) {
    std::array<WriteField,4> a{};
    for(size_t i=0;i<a.size();++i) {auto it=d.find(layout[i].id);if(it!=d.end())a[i]=std::visit([](auto& v)->WriteField{return &v;},it->second);}
    return a;
}
bool same(const Sample& a,const Sample& b) {return a.id==b.id&&a.stamp==b.stamp&&a.text==b.text&&a.payload==b.payload;}
template<class F> void invalid(F f) {bool caught=false;try{f();}catch(const std::invalid_argument&){caught=true;}CHECK(caught);}
int main() {
    const SlotFinalPlan plan{FinalSchema(fields),layout};
    invalid([]{SlotFinalPlan p{FinalSchema(fields),{{5,Kind::U32}}};});
    invalid([]{auto l=layout;l[0]=l[1];SlotFinalPlan p{FinalSchema(fields),l};});
    invalid([]{auto l=layout;l[0].kind=Kind::String;SlotFinalPlan p{FinalSchema(fields),l};});
    invalid([]{auto l=layout;l[0].id=200;SlotFinalPlan p{FinalSchema(fields),l};});
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2}) for(auto e:{Endianness::LITTLE,Endianness::BIG}) {
        Options o;o.version=v;o.endian=e;
        for(size_t n:{size_t(0),size_t(65536),size_t(1048576),size_t(10485760)}) {
            Sample s{0x01020304u,0x0102030405060708ull,u8"한글 English",Octets(n,0x5a)};
            const auto a=read_slots(s);const auto d=dynamic(s);const auto b=dynamic_read(d);
            Octets wire,dwire;size_t length=0;
            CHECK(plan.serialize(a.data(),a.size(),o,wire));CHECK(plan.serialize(b.data(),b.size(),o,dwire));CHECK(wire==dwire);
            CHECK(plan.serialized_size(a.data(),a.size(),o,length));CHECK(length==wire.size());
            CdrBuffer raw(v,e);CHECK(write_encapsulation(raw,Encoding::PLAIN,WireContext::RTPS));CHECK(raw.write_scalar(&s.id,4));CHECK(raw.write_scalar(&s.stamp,8));CHECK(ValueCodec::write_string(raw,s.text,128));CHECK(ValueCodec::write_primitive_sequence(raw,s.payload.data(),n,1,16u*1024u*1024u));CHECK(finish_rtps_encapsulation(raw));CHECK(raw.bytes()==wire);
            Sample out;CHECK(plan.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};},write_slots));CHECK(same(out,s));
            auto dout=dynamic(Sample{});CHECK(plan.deserialize(dout,o,Trust::Untrusted,wire.data(),wire.size(),[]{return dynamic(Sample{});},dynamic_write));CHECK(dout==d);
            CHECK(!plan.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size()-4,[]{return Sample{};},write_slots));CHECK(same(out,s));
            auto bad=a;bad[1]=&s.id;Octets keep{9};size_t keep_size=99;
            CHECK(!plan.serialize(bad.data(),bad.size(),o,keep));CHECK(keep==Octets{9});CHECK(!plan.serialized_size(bad.data(),bad.size(),o,keep_size));CHECK(keep_size==99);
            bad=a;bad[1]=static_cast<const std::string*>(nullptr);CHECK(!plan.serialize(bad.data(),bad.size(),o,keep));CHECK(keep==Octets{9});
            CHECK(!plan.serialize(nullptr,a.size(),o,keep));CHECK(!plan.serialize(a.data(),a.size()-1,o,keep));CHECK(keep==Octets{9});
            CHECK(!plan.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};},[](Sample& x){auto w=write_slots(x);w[1]=&x.id;return w;}));CHECK(same(out,s));
            Options limited=o;limited.work_budget=0;CHECK(!plan.deserialize(out,limited,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};},write_slots));CHECK(same(out,s));
            bool threw=false;try{plan.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};},[](Sample&)->std::array<WriteField,4>{throw std::bad_alloc();});}catch(const std::bad_alloc&){threw=true;}CHECK(threw&&same(out,s));
            const SlotFinalPlan restricted{FinalSchema(fields,{v!=CdrVersion::XCDR1,v!=CdrVersion::XCDR2}),layout};
            CHECK(!restricted.serialize(a.data(),a.size(),o,keep));CHECK(!restricted.deserialize(out,o,Trust::Local,wire.data(),wire.size(),[]{return Sample{};},write_slots));CHECK(same(out,s));
            std::cout<<"PASS slots version="<<int(v)<<" endian="<<int(e)<<" payload="<<n<<" bytes="<<length<<'\n';
        }
    }
    const SlotFinalPlan empty{FinalSchema({}),{}};Octets wire;Options o;CHECK(empty.serialize(nullptr,0,o,wire));CHECK(empty.decode_stage(nullptr,0,o,Trust::Local,wire.data(),wire.size()));
    std::cout<<"PASS slot binding and failure checks\n";
}
