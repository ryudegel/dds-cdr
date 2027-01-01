// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
using namespace dds::cdr;
static void check(bool v){if(!v)std::abort();}
static bool write_element(CdrBuffer& b,size_t,void*){return ValueCodec::write_string(b,"a",1);}
static bool read_element(CdrBuffer& b,size_t,void*){std::string s;return ValueCodec::read_string(b,s,1)&&s=="a";}
static bool write_pair(CdrBuffer& b,size_t i,void*){uint32_t key=static_cast<uint32_t>(i+1);return b.write_scalar(&key,4)&&write_element(b,i,nullptr);}
static bool read_pair(CdrBuffer& b,size_t i,void*){uint32_t key=0;return b.read_scalar(&key,4)&&key==i+1&&read_element(b,i,nullptr);}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto k:{CollectionKind::ARRAY,CollectionKind::SEQUENCE,CollectionKind::MAP}){
        CdrBuffer b(v,e);
        const bool map=k==CollectionKind::MAP, del=v==CdrVersion::XCDR2, le=e==Endianness::LITTLE;
        std::vector<uint8_t> g;
        auto u32=[&](uint8_t x){if(le)g.insert(g.end(),{x,0,0,0});else g.insert(g.end(),{0,0,0,x});};
        if(del)u32(static_cast<uint8_t>(map?10:k==CollectionKind::ARRAY?6:10));
        if(k!=CollectionKind::ARRAY&&!(del&&map))u32(1);
        if(map)u32(1);
        u32(2);g.insert(g.end(),{97,0});
        check(CollectionCodec::write(b,k,false,1,4,map?write_pair:write_element,nullptr));
        check(b.bytes()==g);check(b.load(g.data(),g.size()));
        size_t n=0;check(CollectionCodec::read(b,k,false,1,4,map?read_pair:read_element,nullptr,n)&&n==1&&b.remaining()==0);
        check(b.load(g.data(),g.size()-1));check(!CollectionCodec::read(b,k,false,1,4,map?read_pair:read_element,nullptr,n));
    }
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(auto kind:{CollectionKind::ARRAY,CollectionKind::SEQUENCE,CollectionKind::MAP})
    for(bool primitive:{false,true}){
        CdrBuffer b(version,endian);
        size_t calls=0,count=99;
        auto empty=[](CdrBuffer&,size_t,void* ctx){++*static_cast<size_t*>(ctx);return true;};
        const auto invalid=static_cast<CollectionKind>(99);
        check(!CollectionCodec::write(b,invalid,primitive,1,3,empty,&calls)&&calls==0&&b.bytes().empty());
        check(!CollectionCodec::read(b,invalid,primitive,1,3,empty,&calls,count)&&calls==0&&count==99&&b.position()==0);
        const bool progress=version==CdrVersion::XCDR2&&!primitive&&kind==CollectionKind::MAP;
        check(CollectionCodec::write(b,kind,primitive,3,3,empty,&calls,Xcdr2MapProfile::COUNTED)==!progress);
        if(progress){check(calls==1&&b.bytes().empty());continue;}
        check(calls==3);
        const auto wire=b.bytes();
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_limits(2,16));calls=0;
        check(!CollectionCodec::read(b,kind,primitive,3,3,empty,&calls,count,Xcdr2MapProfile::COUNTED)&&calls==0&&count==99&&b.position()==0);
        check(b.configure_decode_limits(3,16));
        check(CollectionCodec::read(b,kind,primitive,3,3,empty,&calls,count,Xcdr2MapProfile::COUNTED)&&calls==3&&count==3&&b.remaining()==0);
        check(b.reset_output());
        // A callback must not rewind the cursor even in a counted loop.
        const uint8_t prefix=7;
        check(b.write_bytes(&prefix,1));
        auto put=[](CdrBuffer& buf,size_t,void*){const uint8_t x=1;return buf.write_bytes(&x,1);};
        check(CollectionCodec::write(b,kind,primitive,1,1,put,nullptr,Xcdr2MapProfile::COUNTED));
        const auto sample=b.bytes();
        check(b.borrow_input(sample.data(),sample.size())&&b.seek(1)&&b.configure_decode_limits(1,16));
        auto rewind=[](CdrBuffer& buf,size_t,void*){return buf.position()>0&&buf.seek(buf.position()-1);};
        count=99;
        check(!CollectionCodec::read(b,kind,primitive,1,1,rewind,nullptr,count,Xcdr2MapProfile::COUNTED)&&count==99&&b.position()==1);
        check(b.consume_elements(1)&&!b.consume_elements(1));
        check(b.reset_output());
    }
    // REV-08: a schema with nonempty elements can reject a large count
    // before callbacks, while explicit zero-size schemas remain supported.
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(version,endian);
        const uint32_t million=1000000;
        check(b.write_scalar(&million,4));
        const auto wire=b.bytes();
        size_t calls=0,count=99;
        auto empty=[](CdrBuffer&,size_t,void* ctx){++*static_cast<size_t*>(ctx);return true;};
        check(b.borrow_input(wire.data(),wire.size()));
        check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,million,empty,&calls,count,Xcdr2MapProfile::COUNTED,1)&&calls==0&&count==99&&b.position()==0);
        check(b.consume_elements(million)&&!b.consume_elements(1));
        check(b.reset_output());
        const uint32_t two=2;const uint8_t payload[]={1,2};
        check(b.write_scalar(&two,4)&&b.write_bytes(payload,2));
        const auto sample=b.bytes();
        check(b.borrow_input(sample.data(),sample.size()));
        auto one=[](CdrBuffer& buf,size_t,void* ctx){uint8_t x=0;++*static_cast<size_t*>(ctx);return buf.read_bytes(&x,1);};
        check(CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,2,one,&calls,count,Xcdr2MapProfile::COUNTED,1)&&count==2&&calls==2&&b.remaining()==0);
        check(b.borrow_input(sample.data(),sample.size()));calls=0;count=99;
        check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,2,empty,&calls,count,Xcdr2MapProfile::COUNTED,1)&&calls==1&&count==99&&b.position()==0);
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_limits(3,16));calls=0;
        check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,million,empty,&calls,count,Xcdr2MapProfile::COUNTED,0)&&calls==0&&b.position()==0);
        check(b.reset_output()&&b.write_scalar(&two,4));
        const auto zero_wire=b.bytes();check(b.borrow_input(zero_wire.data(),zero_wire.size()));
        check(CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,2,empty,&calls,count,Xcdr2MapProfile::COUNTED,0)&&calls==2&&count==2);
        check(b.reset_output());
    }

}
