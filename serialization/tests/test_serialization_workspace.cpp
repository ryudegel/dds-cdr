// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <array>
#include <iostream>
#include <new>
using namespace dds::serialization;
namespace cdr = dds::cdr;
#define CHECK(x) do {if(!(x)) throw std::runtime_error(#x);} while(false)
struct Sample { uint32_t id; Octets payload; };
ReadField get(const Sample& s,uint32_t id) {return id==1?ReadField(&s.id):ReadField(&s.payload);}
WriteField edit(Sample& s,uint32_t id) {return id==1?WriteField(&s.id):WriteField(&s.payload);}
ReadField throwing_get(const Sample& s,uint32_t id) {if(id==2) throw std::bad_alloc();return &s.id;}
int main(){
    const SerializationSchema schema({{1,Kind::U32,0},{2,Kind::Octets,16u*1024u*1024u}});
    const SlotSerializationPlan p{schema,{{2,Kind::Octets},{1,Kind::U32}}};
    const TypedSerializationPlan<Sample> t{schema,{get,edit}}, throwing{schema,{throwing_get,edit}};
    for(auto v:{cdr::CdrVersion::XCDR1,cdr::CdrVersion::XCDR2})for(auto e:{cdr::Endianness::LITTLE,cdr::Endianness::BIG}){
        Options o;o.version=v;o.endian=e;SerializationWorkspace w(o);
        for(size_t n:{size_t(0),size_t(65536),size_t(1048576),size_t(10485760)}){
            Sample sample{42,Octets(n,0x5a)};const std::array<ReadField,2> r{&sample.payload,&sample.id};
            Octets ref,out;CHECK(p.serialize(r.data(),r.size(),o,ref));
            CHECK(p.serialize(r.data(),r.size(),w,out)&&out==ref);
            const auto* a=out.data();CHECK(p.serialize(r.data(),r.size(),w,out)&&out==ref);
            const auto* b=out.data();CHECK(a!=b);
            CHECK(p.serialize(r.data(),r.size(),w,out)&&out==ref&&out.data()==a);
            CHECK(t.serialize(sample,w,out)&&out==ref&&out.data()==b);
            auto bad=r;bad[0]=&sample.id;const auto* saved=out.data();
            CHECK(!p.serialize(bad.data(),bad.size(),w,out)&&out==ref&&out.data()==saved);
            CHECK(!p.serialize(nullptr,r.size(),w,out)&&out==ref);
            CHECK(!p.serialize(r.data(),1,w,out)&&out==ref);
            bool threw=false;try{throwing.serialize(sample,w,out);}catch(const std::bad_alloc&){threw=true;}
            CHECK(threw&&out==ref&&out.data()==saved);
            CHECK(t.serialize(sample,w,out)&&out==ref);
            // Source may be the current output; staging writes independently.
            const auto before=out;const std::array<ReadField,2> alias{&out,&sample.id};
            Sample alias_ref{sample.id,before};Octets expected;
            CHECK(t.serialize(alias_ref,o,expected));CHECK(p.serialize(alias.data(),alias.size(),w,out)&&out==expected);
            const SlotSerializationPlan restricted{SerializationSchema(schema.members(),{v!=cdr::CdrVersion::XCDR1,v!=cdr::CdrVersion::XCDR2}),{{2,Kind::Octets},{1,Kind::U32}}};
            CHECK(!restricted.serialize(r.data(),r.size(),w,out)&&out==expected);
            Options small=o;small.sample_limit=4;SerializationWorkspace limited(small);
            CHECK(!p.serialize(r.data(),r.size(),limited,out)&&out==expected);
            CHECK(t.serialize(sample,w,out)&&out==ref);
        }
    }
    Options invalid;invalid.depth=0;bool rejected=false;try{SerializationWorkspace w(invalid);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
    std::cout<<"PASS workspace reuse, unchanged output on failure/exception, recovery, representation and limits\n";
}
