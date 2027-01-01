// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <dds/serialization/PrimitiveCollection.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <optional>
#include <iostream>
using namespace dds::serialization;
using namespace dds::cdr;
#define CHECK(x) do {if(!(x)) throw std::runtime_error(#x);} while(false)
template<class T> struct Static { uint8_t id=0; std::array<T,3> a{}; std::vector<T> s; };
template<class T> struct Runtime { uint8_t id=0; std::vector<T> a,s; };
template<class T> void run(const Options& o,size_t count) {
    const Kind k=dds::serialization::detail::primitive_kind<T>();
    const SlotSerializationPlan p{SerializationSchema({{1,Kind::U8,0},{2,Kind::PrimitiveArray,3,0,k},{3,Kind::PrimitiveSequence,16u*1024u*1024u,0,k}}),{{3,Kind::PrimitiveSequence},{1,Kind::U8},{2,Kind::PrimitiveArray}}};
    Static<T> src{42,{T(1),T(2),T(3)},std::vector<T>(count,T(5))};
    Runtime<T> dyn{src.id,{src.a.begin(),src.a.end()},src.s};
    auto a=PrimitiveReadView::array(src.a),s=PrimitiveReadView::sequence(src.s);
    auto da=PrimitiveReadView::array(dyn.a),ds=PrimitiveReadView::sequence(dyn.s);
    const std::array<ReadField,3> r{&s,&src.id,&a},dr{&ds,&dyn.id,&da};
    Octets x,y;size_t n=0;
    CHECK(p.serialize(r.data(),r.size(),o,x));CHECK(p.serialize(dr.data(),dr.size(),o,y)&&x==y);
    CHECK(p.serialized_size(r.data(),r.size(),o,n)&&n==x.size());
    CdrBuffer raw(o.version,o.endian);CHECK(write_encapsulation(raw,Encoding::PLAIN,WireContext::RTPS));
    CHECK(raw.write_scalar(&src.id,1));CHECK(ValueCodec::write_primitive_array(raw,src.a.data(),3,sizeof(T)));
    CHECK(ValueCodec::write_primitive_sequence(raw,src.s.data(),src.s.size(),sizeof(T),16u*1024u*1024u));
    CHECK(finish_rtps_encapsulation(raw)&&raw.bytes()==x);
    // The binding views must survive the synchronous decode call. The optional
    // holders own view descriptors only, never the stage's data.
    std::optional<PrimitiveWriteView> av,sv;
    auto bind=[&](auto& t){av=PrimitiveWriteView::array(t.a);sv=PrimitiveWriteView::sequence(t.s);return std::array<WriteField,3>{&*sv,&t.id,&*av};};
    Static<T> out;
    CHECK(p.deserialize(out,o,Trust::Untrusted,x.data(),x.size(),[]{return Static<T>{};},bind));
    CHECK(out.id==src.id&&out.a==src.a&&out.s==src.s);
    Runtime<T> dout;
    CHECK(p.deserialize(dout,o,Trust::Untrusted,x.data(),x.size(),[]{return Runtime<T>{0,std::vector<T>(3),{}};},bind));
    CHECK(dout.id==dyn.id&&dout.a==dyn.a&&dout.s==dyn.s);
    CHECK(!p.deserialize(out,o,Trust::Untrusted,x.data(),x.size()-1,[]{return Static<T>{};},bind));
    CHECK(out.id==src.id&&out.a==src.a&&out.s==src.s);
    Options limited=o;limited.byte_budget=1;limited.work_budget=1;
    CHECK(!p.deserialize(out,limited,Trust::Untrusted,x.data(),x.size(),[]{return Static<T>{};},bind));
    CHECK(out.id==src.id&&out.a==src.a&&out.s==src.s);
    if(count) {
        limited=o;limited.byte_budget=0;
        CHECK(!p.deserialize(out,limited,Trust::Untrusted,x.data(),x.size(),[]{return Static<T>{};},bind));
        CHECK(out.id==src.id&&out.a==src.a&&out.s==src.s);
    }
    auto bad=r;bad[2]=&s;Octets keep{9};size_t old=99;
    CHECK(!p.serialize(bad.data(),bad.size(),o,keep)&&keep==Octets{9});
    CHECK(!p.serialized_size(bad.data(),bad.size(),o,old)&&old==99);
    std::array<T,2> short_array{};auto wrong=PrimitiveReadView::array(short_array);bad[2]=&wrong;
    CHECK(!p.serialize(bad.data(),bad.size(),o,keep)&&keep==Octets{9});
    const SlotSerializationPlan bounded{SerializationSchema({{3,Kind::PrimitiveSequence,0,0,k}}),{{3,Kind::PrimitiveSequence}}};
    const ReadField v=&s;
    if(count) CHECK(!bounded.serialize(&v,1,o,keep)&&keep==Octets{9});
    if(count) CHECK(!bounded.serialized_size(&v,1,o,old)&&old==99);
}
void reject(Member m){bool ok=false;try{SerializationSchema s({m});}catch(const std::invalid_argument&){ok=true;}CHECK(ok);}
int main(){
    reject({1,Kind::PrimitiveArray,0,0,Kind::U32});reject({1,Kind::PrimitiveArray,SIZE_MAX,0,Kind::U32});
    reject({1,Kind::PrimitiveSequence,4,0,Kind::Bool});reject({1,Kind::PrimitiveSequence,4,1,Kind::U32});
    reject({1,Kind::U32,0,0,Kind::U32});
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        Options o;o.version=v;o.endian=e;
        run<int8_t>(o,4);run<uint8_t>(o,4);run<int16_t>(o,4);run<uint16_t>(o,4);
        run<int32_t>(o,4);run<uint32_t>(o,4);run<int64_t>(o,4);run<uint64_t>(o,4);
        run<float>(o,4);run<double>(o,4);run<char16_t>(o,4);run<uint32_t>(o,0);run<char>(o,4);run<char>(o,0);
        for(size_t n:{size_t(16384),size_t(262144),size_t(2621440)})run<uint32_t>(o,n);
        for(size_t n:{size_t(65536),size_t(1048576),size_t(10485760)})run<uint8_t>(o,n);
        const SlotSerializationPlan p{SerializationSchema({{1,Kind::PrimitiveArray,2,0,Kind::U16}}),{{1,Kind::PrimitiveArray}}};
        uint16_t values[2]={0x0102,0x0304};auto a=PrimitiveReadView::array(values);ReadField r=&a;Octets wire;
        CHECK(p.serialize(&r,1,o,wire));const uint8_t enc=uint8_t((v==CdrVersion::XCDR1?0:6)+(e==Endianness::LITTLE?1:0));
        CHECK(wire==(e==Endianness::LITTLE?Octets{0,enc,0,0,2,1,4,3}:Octets{0,enc,0,0,1,2,3,4}));
        uint16_t out[2]={};auto av=PrimitiveWriteView::array(out);WriteField w=&av;
        CHECK(p.decode_stage(&w,1,o,Trust::Untrusted,wire.data(),wire.size())&&out[0]==values[0]&&out[1]==values[1]);
        std::array<uint16_t,1> short_array{};auto wrong=PrimitiveWriteView::array(short_array);w=&wrong;
        CHECK(!p.decode_stage(&w,1,o,Trust::Untrusted,wire.data(),wire.size()));
        // Sequence stage must not own the borrowed input range.
        const SlotSerializationPlan seq{SerializationSchema({{1,Kind::PrimitiveSequence,64,0,Kind::U8}}),{{1,Kind::PrimitiveSequence}}};
        const Octets payload{1,2,3};auto sr=PrimitiveReadView::sequence(payload);ReadField rf=&sr;
        CHECK(seq.serialize(&rf,1,o,wire));const auto saved=wire;
        auto alias=PrimitiveWriteView::sequence(wire);WriteField wf=&alias;
        CHECK(!seq.decode_stage(&wf,1,o,Trust::Untrusted,wire.data(),wire.size())&&wire==saved);
        Octets dest{9};dest.reserve(64);auto good=PrimitiveWriteView::sequence(dest);wf=&good;
        CHECK(good.octet_sequence()==&dest && sr.element()==Kind::U8);
        auto* original=dest.data();const auto capacity=dest.capacity();
        CHECK(seq.decode_stage(&wf,1,o,Trust::Untrusted,wire.data(),wire.size()));
        CHECK(dest==payload && dest.data()==original && dest.capacity()==capacity);
        const Octets empty;auto er=PrimitiveReadView::sequence(empty);rf=&er;Octets empty_wire;
        CHECK(seq.serialize(&rf,1,o,empty_wire));
        CHECK(seq.decode_stage(&wf,1,o,Trust::Untrusted,empty_wire.data(),empty_wire.size()));
        CHECK(dest.empty() && dest.capacity()==capacity);
        dest={9};
        std::fill(wire.begin()+4,wire.begin()+8,0xff);
        CHECK(!seq.decode_stage(&wf,1,o,Trust::Untrusted,wire.data(),wire.size())&&dest==Octets{9});
        const std::vector<int8_t> wrong_kind{1,2,3};auto bad_kind=PrimitiveReadView::sequence(wrong_kind);rf=&bad_kind;
        CHECK(!seq.serialize(&rf,1,o,wire));
        std::cout<<"PASS bulk arrays/sequences version="<<int(v)<<" endian="<<int(e)<<'\n';
    }
}
