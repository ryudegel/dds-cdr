// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <array>
#include <cstring>
#include <iostream>
#include <limits>
using namespace dds::serialization;
using namespace dds::cdr;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while(false)
template<class T> ReadField get(const T& v,uint32_t) {return &v;}
template<class T> WriteField edit(T& v,uint32_t) {return &v;}
template<class T> bool equal(const T& a,const T& b) {
    if constexpr(std::is_floating_point_v<T>) return std::memcmp(&a,&b,sizeof(T))==0;
    else return a==b;
}
template<class T,class Encode>
void check_value(Member m,const T& value,const Options& o,Encode encode) {
    const SlotSerializationPlan slots{SerializationSchema({m}),{{m.id,m.kind}}};
    const TypedSerializationPlan<T> typed{SerializationSchema({m}),{get<T>,edit<T>}};
    Octets a,b;size_t n=0;
    const ReadField r=&value;
    CHECK(slots.serialize(&r,1,o,a));CHECK(typed.serialize(value,o,b));CHECK(a==b);
    CHECK(slots.serialized_size(&r,1,o,n)&&n==a.size());CHECK(typed.serialized_size(value,o,n)&&n==a.size());
    CdrBuffer raw(o.version,o.endian);CHECK(write_encapsulation(raw,Encoding::PLAIN,WireContext::RTPS));
    CHECK(encode(raw,value));CHECK(finish_rtps_encapsulation(raw));CHECK(raw.bytes()==a);
    T dst{};const auto bind=[](T& x){return std::array<WriteField,1>{&x};};
    CHECK(slots.deserialize(dst,o,Trust::Untrusted,a.data(),a.size(),[]{return T{};},bind));CHECK(equal(dst,value));
    CHECK(typed.deserialize(dst,o,Trust::Untrusted,a.data(),a.size(),[]{return T{};}));CHECK(equal(dst,value));
    CHECK(!slots.deserialize(dst,o,Trust::Untrusted,a.data(),a.size()-1,[]{return T{};},bind));CHECK(equal(dst,value));
    const ReadField null{};Octets keep{0xab};size_t keep_n=99;
    CHECK(!slots.serialize(&null,1,o,keep)&&keep==Octets{0xab});
    CHECK(!slots.serialized_size(&null,1,o,keep_n)&&keep_n==99);
}
template<class T> void scalar(Kind kind,T value,const Options& o) {
    check_value({17,kind,0},value,o,[](CdrBuffer& b,const T& x){return b.write_scalar(&x,sizeof(T));});
}
template<class T> void reject_value(Member m,const T& value,const Options& o) {
    const SlotSerializationPlan p{SerializationSchema({m}),{{m.id,m.kind}}};const ReadField r=&value;
    Octets keep{0xab};size_t n=99;
    CHECK(!p.serialize(&r,1,o,keep)&&keep==Octets{0xab});CHECK(!p.serialized_size(&r,1,o,n)&&n==99);
}
void reject_schema(Member m) {
    bool rejected=false;try{SerializationSchema p({m});}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
}
int main(){
    reject_schema({1,Kind::Enum,0,0});reject_schema({1,Kind::Enum,0,33});reject_schema({1,Kind::Enum,1,8});
    reject_schema({1,Kind::Bitmask,0,0});reject_schema({1,Kind::Bitmask,0,65});reject_schema({1,Kind::F128,0,1});
    reject_schema({1,Kind::Char16,1});reject_schema({1,Kind::WString,64,1});
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        Options o;o.version=v;o.endian=e;
        check_value({1,Kind::Bool,0},true,o,[](CdrBuffer& b,bool x){return ValueCodec::write_bool(b,x);});
        check_value({1,Kind::Bool,0},false,o,[](CdrBuffer& b,bool x){return ValueCodec::write_bool(b,x);});
        scalar(Kind::I8,int8_t(-128),o);scalar(Kind::U8,uint8_t(255),o);scalar(Kind::Char8,uint8_t('A'),o);
        scalar(Kind::Char16,char16_t(0xd55c),o);scalar(Kind::I16,int16_t(-32768),o);scalar(Kind::U16,uint16_t(65535),o);
        scalar(Kind::I32,std::numeric_limits<int32_t>::min(),o);scalar(Kind::U32,UINT32_MAX,o);
        scalar(Kind::I64,std::numeric_limits<int64_t>::min(),o);scalar(Kind::U64,UINT64_MAX,o);
        scalar(Kind::F32,-0.0f,o);scalar(Kind::F64,-0.0,o);
        uint32_t fbits=0x7fc12345;float f;std::memcpy(&f,&fbits,4);scalar(Kind::F32,f,o);
        uint64_t dbits=0x7ff8123456789abcull;double d;std::memcpy(&d,&dbits,8);scalar(Kind::F64,d,o);
        const Float128 quad{0x3f,0xff,0,1,2,3,4,5,6,7,8,9,10,11,12,13};
        check_value({1,Kind::F128,0},quad,o,[](CdrBuffer& b,const Float128& x){return ValueCodec::write_float128(b,x);});
        for(unsigned bits:{1u,8u,9u,16u,17u,32u}){
            const int32_t x=bits<=8?-128:bits<=16?-32768:INT32_MIN;
            check_value({1,Kind::Enum,0,bits},x,o,[=](CdrBuffer& b,int32_t y){return ValueCodec::write_enum(b,y,bits);});
        }
        for(unsigned bits:{1u,8u,9u,16u,17u,32u,33u,64u}){
            const uint64_t x=bits==64?UINT64_MAX:((uint64_t(1)<<bits)-1);
            check_value({1,Kind::Bitmask,0,bits},x,o,[=](CdrBuffer& b,uint64_t y){return ValueCodec::write_bitmask(b,y,bits);});
        }
        for(const auto& w:{std::u16string{},std::u16string(u"\ud55c\uae00 English")}){
            check_value({1,Kind::WString,64},w,o,[](CdrBuffer& b,const std::u16string& x){return ValueCodec::write_wstring(b,x,64);});
        }
        reject_value({1,Kind::Enum,0,8},int32_t(128),o);reject_value({1,Kind::Enum,0,16},int32_t(-32769),o);
        reject_value({1,Kind::Bitmask,0,9},uint64_t(512),o);reject_value({1,Kind::WString,1},std::u16string(u"AB"),o);
        reject_value({1,Kind::WString,64},std::u16string(1,0xfeff),o);reject_value({1,Kind::WString,64},std::u16string(1,0),o);
        // Independent single-scalar framing golden and malformed bool decode.
        const SlotSerializationPlan bp{SerializationSchema({{1,Kind::Bool,0}}),{{1,Kind::Bool}}};
        const bool yes=true;ReadField r=&yes;Octets wire;CHECK(bp.serialize(&r,1,o,wire));
        const uint8_t enc=uint8_t((v==CdrVersion::XCDR1?0:6)+(e==Endianness::LITTLE?1:0));
        CHECK(wire==(Octets{0,enc,0,3,1,0,0,0}));wire[4]=2;
        bool out=true;CHECK(!bp.deserialize(out,o,Trust::Untrusted,wire.data(),wire.size(),[]{return false;},[](bool& x){return std::array<WriteField,1>{&x};})&&out);
        // Combined mixed-width alignment; ordered differently in consumer slots.
        const SlotSerializationPlan mixed{SerializationSchema({{1,Kind::Bool,0},{2,Kind::F128,0},{3,Kind::Enum,0,16},{4,Kind::WString,64}}),{{4,Kind::WString},{2,Kind::F128},{1,Kind::Bool},{3,Kind::Enum}}};
        const std::u16string text=u"\ud55c\uae00";const int32_t enumval=-3;
        const std::array<ReadField,4> r4{&text,&quad,&yes,&enumval};size_t n=0;
        CHECK(mixed.serialize(r4.data(),r4.size(),o,wire));CHECK(mixed.serialized_size(r4.data(),r4.size(),o,n)&&n==wire.size());
        CdrBuffer ref(v,e);CHECK(write_encapsulation(ref,Encoding::PLAIN,WireContext::RTPS));
        CHECK(ValueCodec::write_bool(ref,yes)&&ValueCodec::write_float128(ref,quad)&&ValueCodec::write_enum(ref,enumval,16)&&ValueCodec::write_wstring(ref,text,64)&&finish_rtps_encapsulation(ref));CHECK(ref.bytes()==wire);
        // Basic permits lone surrogate by caller contract, Strict rejects it.
        const SlotSerializationPlan wp{SerializationSchema({{1,Kind::WString,64}}),{{1,Kind::WString}}};
        const std::u16string bad(1,0xd800);r=&bad;CHECK(wp.serialize(&r,1,o,wire));
        std::u16string dst=u"keep";auto bind=[](std::u16string& x){return std::array<WriteField,1>{&x};};
        CHECK(!wp.deserialize(dst,o,Trust::Untrusted,wire.data(),wire.size(),[]{return std::u16string{};},bind)&&dst==u"keep");
        CHECK(wp.deserialize(dst,o,Trust::Local,wire.data(),wire.size(),[]{return std::u16string{};},bind)&&dst==bad);
        const SerializationPlan old({{1,Kind::Bool,0}});Octets keep{9};
        const Access access{[](const void* p,uint32_t){return p;},[](void* p,uint32_t){return p;}};
        CHECK(!old.serialize(&yes,access,o,keep)&&keep==Octets{9});
        std::cout<<"PASS extended scalar kinds version="<<int(v)<<" endian="<<int(e)<<'\n';
    }
}
