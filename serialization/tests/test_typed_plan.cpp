// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SerializationPlan.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <map>
#include <iostream>
#include <new>
using namespace dds::serialization;
using namespace dds::cdr;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
struct Sample { uint32_t id=0; uint64_t stamp=0; std::string text; Octets payload; };
using Dynamic = std::map<uint32_t,std::variant<uint32_t,uint64_t,std::string,Octets>>;
ReadField get(const Sample& s,uint32_t id) {
    switch(id) {case 1:return &s.id;case 2:return &s.stamp;case 3:return &s.text;case 4:return &s.payload;default:return {};}
}
WriteField edit(Sample& s,uint32_t id) {
    switch(id) {case 1:return &s.id;case 2:return &s.stamp;case 3:return &s.text;case 4:return &s.payload;default:return {};}
}
ReadField dynamic_get(const Dynamic& s,uint32_t id) {
    auto it=s.find(id); if(it==s.end()) return {};
    return std::visit([](const auto& v)->ReadField{return &v;},it->second);
}
WriteField dynamic_edit(Dynamic& s,uint32_t id) {
    auto it=s.find(id); if(it==s.end()) return {};
    return std::visit([](auto& v)->WriteField{return &v;},it->second);
}
Dynamic dynamic(const Sample& s) { return {{1,s.id},{2,s.stamp},{3,s.text},{4,s.payload}}; }
bool same(const Sample& a,const Sample& b) {return a.id==b.id && a.stamp==b.stamp && a.text==b.text && a.payload==b.payload;}
template<class F> void invalid(F f) {bool caught=false;try{f();}catch(const std::invalid_argument&){caught=true;}CHECK(caught);}
int main() {
    const std::vector<Member> fields{{1,Kind::U32,0},{2,Kind::U64,0},{3,Kind::String,128},{4,Kind::Octets,16u*1024u*1024u}};
    invalid([]{SerializationSchema s({{1,Kind::U32,0},{1,Kind::U64,0}});});
    invalid([]{SerializationSchema s({{0x10000000,Kind::U32,0}});});
    invalid([]{SerializationSchema s({{1,Kind::U32,1}});});
    invalid([]{SerializationSchema s({{1,static_cast<Kind>(99),0}});});
    invalid([&]{SerializationSchema s(fields,{false,false});});
    invalid([&]{TypedSerializationPlan<Sample> p(SerializationSchema(fields),{nullptr,edit});});
    const TypedSerializationPlan<Sample> stat(SerializationSchema(fields),{get,edit});
    const TypedSerializationPlan<Dynamic> dyn(SerializationSchema(fields),{dynamic_get,dynamic_edit});
    const TypedSerializationPlan<Sample> only1(SerializationSchema(fields,{true,false}),{get,edit});
    const TypedSerializationPlan<Sample> only2(SerializationSchema(fields,{false,true}),{get,edit});
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2}) for(auto e:{Endianness::LITTLE,Endianness::BIG}) {
        Options o;o.version=v;o.endian=e;
        auto& allowed=v==CdrVersion::XCDR1?only1:only2;
        auto& rejected=v==CdrVersion::XCDR1?only2:only1;
        for(size_t n:{size_t(0),size_t(65536),size_t(1048576),size_t(10485760)}) {
            Sample sample{0x01020304,0x0102030405060708ull,u8"한글 English",Octets(n,0x7a)};
            Dynamic data=dynamic(sample); Octets a,b; size_t size=0;
            CHECK(stat.serialize(sample,o,a)); CHECK(dyn.serialize(data,o,b)); CHECK(a==b);
            CHECK(stat.serialized_size(sample,o,size));CHECK(size==a.size());
            CdrBuffer raw(v,e);CHECK(write_encapsulation(raw,Encoding::PLAIN,WireContext::RTPS));
            CHECK(raw.write_scalar(&sample.id,4));CHECK(raw.write_scalar(&sample.stamp,8));
            CHECK(ValueCodec::write_string(raw,sample.text,128));CHECK(ValueCodec::write_primitive_sequence(raw,sample.payload.data(),n,1,16u*1024u*1024u));
            CHECK(finish_rtps_encapsulation(raw));CHECK(raw.bytes()==a);
            Sample out; CHECK(allowed.deserialize(out,o,Trust::Untrusted,a.data(),a.size(),[]{return Sample{};})); CHECK(same(out,sample));
            // Decode representation derives from the header, not the write option.
            Options opposite=o;opposite.version=v==CdrVersion::XCDR1?CdrVersion::XCDR2:CdrVersion::XCDR1;
            CHECK(allowed.deserialize(out,opposite,Trust::Untrusted,a.data(),a.size(),[]{return Sample{};}));CHECK(same(out,sample));
            CHECK(!rejected.deserialize(out,o,Trust::Untrusted,a.data(),a.size(),[]{return Sample{};}));CHECK(same(out,sample));
            Octets keep{9};size_t keep_size=123;
            CHECK(!rejected.serialize(sample,o,keep));CHECK(keep==Octets{9});
            CHECK(!rejected.serialized_size(sample,o,keep_size));CHECK(keep_size==123);
            Dynamic dout=dynamic(Sample{});CHECK(dyn.deserialize(dout,o,Trust::Untrusted,a.data(),a.size(),[]{return dynamic(Sample{});}));CHECK(dout==data);
            data[3]=uint64_t(17);CHECK(!dyn.serialize(data,o,keep));CHECK(keep==Octets{9});
            CHECK(!dyn.serialized_size(data,o,keep_size));CHECK(keep_size==123);
            data.erase(3);CHECK(!dyn.serialize(data,o,keep));CHECK(keep==Octets{9});
            CHECK(!dyn.deserialize(dout,o,Trust::Untrusted,a.data(),a.size(),[]{auto d=dynamic(Sample{});d[3]=uint64_t(0);return d;}));CHECK(dout==dynamic(sample));
            CHECK(!dyn.deserialize(dout,o,Trust::Untrusted,a.data(),a.size(),[]{auto d=dynamic(Sample{});d.erase(3);return d;}));CHECK(dout==dynamic(sample));
            CHECK(!stat.deserialize(out,o,Trust::Untrusted,a.data(),a.size()-4,[]{return Sample{};}));CHECK(same(out,sample));
            std::cout<<"PASS typed mode="<<int(v)<<'/'<<int(e)<<" payload="<<n<<'\n';
        }
        Sample sample{1,2,"text",{3}},out{7,8,"keep",{9}}; Octets wire;
        CHECK(stat.serialize(sample,o,wire));
        const TypedSerializationPlan<Sample> nullplan(SerializationSchema(fields),{
            [](const Sample& s,uint32_t id)->ReadField{if(id==3)return static_cast<const std::string*>(nullptr);return get(s,id);},
            [](Sample& s,uint32_t id)->WriteField{if(id==3)return static_cast<std::string*>(nullptr);return edit(s,id);}});
        Octets keep{9};CHECK(!nullplan.serialize(sample,o,keep));CHECK(keep==Octets{9});
        CHECK(!nullplan.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};}));CHECK(out.text=="keep" && out.id==7);
        const TypedSerializationPlan<Sample> throwing(SerializationSchema(fields),{
            [](const Sample& s,uint32_t id)->ReadField{if(id==3)throw std::bad_alloc();return get(s,id);},
            [](Sample& s,uint32_t id)->WriteField{if(id==3)throw std::bad_alloc();return edit(s,id);}});
        bool caught=false;try{throwing.serialize(sample,o,keep);}catch(const std::bad_alloc&){caught=true;}CHECK(caught&&keep==Octets{9});
        caught=false;try{throwing.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};});}catch(const std::bad_alloc&){caught=true;}CHECK(caught&&out.text=="keep"&&out.id==7);
        Sample bad{1,2,std::string(1,char(0xff)),{}};CHECK(stat.serialize(bad,o,wire));
        CHECK(!stat.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return Sample{};}));CHECK(out.text=="keep");
        CHECK(stat.deserialize(out,o,Trust::Local,wire.data(),wire.size(),[]{return Sample{};}));CHECK(out.text==bad.text);
    }
    std::cout<<"PASS schema rejection, type mismatch, missing/null, representation, callback exception and strict policy\n";
}
