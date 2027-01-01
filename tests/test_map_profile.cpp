// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Entry {uint32_t key;std::string value;};
struct ReadState {size_t calls=0;};
static bool put(CdrBuffer& b,size_t i,void* ctx){
    const auto& item=static_cast<const Entry*>(ctx)[i];
    return b.write_scalar(&item.key,4)&&ValueCodec::write_string(b,item.value,8);
}
static bool get(CdrBuffer& b,size_t i,void* ctx){
    auto& state=*static_cast<ReadState*>(ctx);++state.calls;
    uint32_t key=0;std::string s;
    return b.read_scalar(&key,4)&&key==7+i&&ValueCodec::read_string(b,s,8)&&s=="A";
}
static void word(std::vector<uint8_t>& b,uint32_t v,bool le){
    for(unsigned i=0;i<4;++i)b.push_back(static_cast<uint8_t>(v>>(8*(le?i:3-i))));
}
// Codex 9141761 report: captured Fast-CDR 2.3.2 vectors for zero/one
// element. Two-element case additionally covers inter-entry alignment.
static std::vector<uint8_t> golden(size_t n,bool le,bool counted){
    std::vector<uint8_t> body;
    if(counted)word(body,static_cast<uint32_t>(n),le);
    for(size_t i=0;i<n;++i){
        while(body.size()%4)body.push_back(0);
        word(body,static_cast<uint32_t>(7+i),le);word(body,2,le);
        body.insert(body.end(),{'A',0});
    }
    std::vector<uint8_t> out;word(out,static_cast<uint32_t>(body.size()),le);
    out.insert(out.end(),body.begin(),body.end());return out;
}
int main(){
    const Entry source[]={{7,"A"},{8,"A"}};
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto profile:{Xcdr2MapProfile::XTYPES_1_3_PRINTED,Xcdr2MapProfile::COUNTED})
    for(size_t n:{size_t(0),size_t(1),size_t(2)}){
        const bool le=e==Endianness::LITTLE,counted=profile==Xcdr2MapProfile::COUNTED;
        auto expected=golden(n,le,counted);
        CdrBuffer b(CdrVersion::XCDR2,e);
        CdrSizeCalculator size(CdrVersion::XCDR2);
        check(size.dheader());
        if(counted)check(size.scalar(4));
        for(size_t i=0;i<n;++i)check(size.scalar(4)&&size.string(1));
        check(size.size()==expected.size());
        check(CollectionCodec::write(b,CollectionKind::MAP,false,n,2,put,const_cast<Entry*>(source),profile)&&b.bytes()==expected);
        if(!counted){
            check(b.reset_output()&&CollectionCodec::write(b,CollectionKind::MAP,false,n,2,put,const_cast<Entry*>(source))&&b.bytes()==expected);
        }
        check(b.borrow_input(expected.data(),expected.size())&&b.configure_decode_limits(n,16));
        size_t count=99;ReadState state;
        check(CollectionCodec::read(b,CollectionKind::MAP,false,0,2,get,&state,count,profile)&&count==n&&state.calls==n&&b.remaining()==0);
        check(!b.consume_elements(1));
        for(size_t len=0;len<expected.size();++len){
            check(b.borrow_input(expected.data(),len));count=99;state={};
            check(!CollectionCodec::read(b,CollectionKind::MAP,false,0,2,get,&state,count,profile)&&count==99&&b.position()==0);
        }
        if(n){
            check(b.borrow_input(expected.data(),expected.size()));count=99;state={};
            check(!CollectionCodec::read(b,CollectionKind::MAP,false,0,n-1,get,&state,count,profile)&&count==99&&b.position()==0);
            check(b.consume_elements(n)&&!b.consume_elements(1));
        }
        if(counted){
            // Count mismatch is rejected, not auto-detected as an old profile.
            auto bad=expected;
            bad.at(le?4u:7u)=static_cast<uint8_t>(n+1);
            check(b.borrow_input(bad.data(),bad.size())&&b.configure_decode_limits(10,16));
            count=99;state={};
            check(!CollectionCodec::read(b,CollectionKind::MAP,false,0,10,get,&state,count,profile)&&count==99&&b.position()==0);
            if(n){
                bad=expected;bad.at(le?4u:7u)=static_cast<uint8_t>(n-1);
                check(b.borrow_input(bad.data(),bad.size()));count=99;state={};
                check(!CollectionCodec::read(b,CollectionKind::MAP,false,0,10,get,&state,count,profile)&&count==99&&b.position()==0);
            }
        }
        // These particular fixtures fail with the opposite profile.
        // This does NOT imply all possible maps can be auto-detected.
        const auto other=counted?Xcdr2MapProfile::XTYPES_1_3_PRINTED:Xcdr2MapProfile::COUNTED;
        check(b.borrow_input(expected.data(),expected.size())&&b.configure_decode_limits(10,16));
        count=99;state={};
        check(!CollectionCodec::read(b,CollectionKind::MAP,false,0,10,get,&state,count,other)&&count==99&&b.position()==0);
        check(b.reset_output());
        auto fail=[](CdrBuffer& x,size_t,void*){uint32_t key=7;check(x.write_scalar(&key,4));return false;};
        check(!CollectionCodec::write(b,CollectionKind::MAP,false,1,2,fail,nullptr,profile)&&b.bytes().empty()&&b.position()==0);
    }
    // R26-08: real schema-classification fixtures. A primitive pair has
    // a count only; a string key makes the pair nonprimitive, even when
    // the value is primitive. The older profile-invariance tests below
    // intentionally treat the primitive flag as an opaque API input.
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto profile:{Xcdr2MapProfile::XTYPES_1_3_PRINTED,Xcdr2MapProfile::COUNTED})
    for(bool primitive:{false,true}){
        const bool le=e==Endianness::LITTLE;
        const bool delimited=v==CdrVersion::XCDR2&&!primitive;
        std::vector<uint8_t> body;
        if(!delimited||profile==Xcdr2MapProfile::COUNTED)word(body,1,le);
        if(primitive)word(body,7,le);
        else {word(body,2,le);body.insert(body.end(),{'A',0,0,0});}
        word(body,9,le);
        std::vector<uint8_t> expected;
        if(delimited)word(expected,static_cast<uint32_t>(body.size()),le);
        expected.insert(expected.end(),body.begin(),body.end());
        auto write_pair=[](CdrBuffer& b,size_t,void* p){
            uint32_t key=7,value=9;
            return (*static_cast<bool*>(p)?b.write_scalar(&key,4):ValueCodec::write_string(b,"A",1))&&b.write_scalar(&value,4);
        };
        auto read_pair=[](CdrBuffer& b,size_t,void* p){
            uint32_t key=0,value=0;std::string s;
            return (*static_cast<bool*>(p)?b.read_scalar(&key,4)&&key==7:ValueCodec::read_string(b,s,1)&&s=="A")&&b.read_scalar(&value,4)&&value==9;
        };
        CdrBuffer b(v,e);check(CollectionCodec::write(b,CollectionKind::MAP,primitive,1,1,write_pair,&primitive,profile)&&b.bytes()==expected);
        check(b.borrow_input(expected.data(),expected.size()));size_t count=99;
        check(CollectionCodec::read(b,CollectionKind::MAP,primitive,0,1,read_pair,&primitive,count,profile)&&count==1&&b.remaining()==0);
    }
    // Profile does not alter XCDR1 or primitive map/sequence/array encodings.
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto k:{CollectionKind::ARRAY,CollectionKind::SEQUENCE,CollectionKind::MAP})
    for(bool primitive:{false,true}){
        if(v==CdrVersion::XCDR2&&!primitive&&k==CollectionKind::MAP)continue;
        CdrBuffer a(v,e),b(v,e);
        check(CollectionCodec::write(a,k,primitive,1,2,put,const_cast<Entry*>(source)));
        check(CollectionCodec::write(b,k,primitive,1,2,put,const_cast<Entry*>(source),Xcdr2MapProfile::COUNTED)&&a.bytes()==b.bytes());
    }
}
