// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
#include <algorithm>
#include <cstring>
using namespace dds::cdr;
namespace {
void check(bool ok){if(!ok)std::abort();}
bool body(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4);}
MemberResult member(CdrBuffer& b,uint32_t id,void*){return id==1?(body(b,nullptr)?MemberResult::HANDLED:MemberResult::ERROR):MemberResult::UNKNOWN;}
MemberResult appendable(CdrBuffer& b,uint32_t id,void*){return id==1?(body(b,nullptr)?MemberResult::HANDLED_APPENDABLE:MemberResult::ERROR):MemberResult::UNKNOWN;}
bool select(void*,uint32_t& id,BodyCodec& codec){id=1;codec=body;return true;}
bool element(CdrBuffer& b,size_t,void*){return body(b,nullptr);}
bool pair(CdrBuffer& b,size_t,void*){std::string x;return body(b,nullptr)&&ValueCodec::read_string(b,x,128);}
struct Result {bool ok;size_t position,remaining;};
Result run(const uint8_t* data,size_t size,unsigned op,uint8_t flags,bool borrowed,StringValidation policy){
    const auto v=(flags&1)?CdrVersion::XCDR2:CdrVersion::XCDR1;
    const auto e=(flags&2)?Endianness::BIG:Endianness::LITTLE;
    const Xcdr1CompatOptions compat{(flags&4)?Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE:Xcdr1ParameterProfile::STRICT,bool(flags&8)};
    const auto profile=(flags&16)?Xcdr2MapProfile::COUNTED:Xcdr2MapProfile::XTYPES_1_3_PRINTED;
    // Keep an independent exact-budget probe before the fuzz payload. Start
    // on an eight-byte boundary so alignment is identical to offset zero.
    // Encapsulation requires absolute offset zero and charges no byte budget.
    const size_t budget=(flags&128)?256:4096;
    const size_t start=op==11?0:budget+8;
    const size_t offset=1+((flags>>5)%7);
    std::vector<uint8_t> storage(offset+start+size,0x41);
    auto* sample=storage.data()+offset;
    if(start){
        for(size_t j=0;j<4;++j)sample[j]=static_cast<uint8_t>(budget>>(8*(e==Endianness::LITTLE?j:3-j)));
    }
    if(size)std::memcpy(sample+start,data,size);
    const size_t end=start+size;
    CdrBuffer b(v,e,8200);check(b.set_string_validation(policy));check(b.configure_decode_budgets(128,budget,16));
    check(borrowed?b.borrow_input(sample,end):b.load(sample,end));check(b.seek(start));
    const unsigned reuse=(flags>>5)%3;
    bool ok=false;
    switch(op){
    case 0: case 16:{std::string s="old";if(reuse)s.reserve(129);if(reuse==2)s.clear();const auto old=s;const auto* ptr=s.data();const auto cap=s.capacity();ok=op==0?ValueCodec::read_string(b,s,128):ValueCodec::read_raw_string(b,s,128);if(!ok)check(s==old&&s.data()==ptr&&s.capacity()==cap);else if(cap>=s.size())check(s.data()==ptr&&s.capacity()==cap);break;}
    case 1:{std::u16string s=u"old";if(reuse)s.reserve(128);if(reuse==2)s.clear();const auto old=s;const auto* ptr=s.data();const auto cap=s.capacity();ok=ValueCodec::read_wstring(b,s,128);if(!ok)check(s==old&&s.data()==ptr&&s.capacity()==cap);else if(cap>=s.size())check(s.data()==ptr&&s.capacity()==cap);break;}
    case 2:{std::vector<uint8_t> s{42};if(reuse)s.reserve(2048);if(reuse==2)s.clear();const auto old=s;const auto* ptr=s.data();const auto cap=s.capacity();ok=ValueCodec::read_primitive_sequence(b,s,size_t(1)<<((flags>>5)%5),128);if(!ok)check(s==old&&s.data()==ptr&&s.capacity()==cap);else if(cap>=s.size())check(s.data()==ptr&&s.capacity()==cap);break;}
    case 3:{bool x=false;ok=ValueCodec::read_bool(b,x);break;}
    case 4:{MemberHeader h;ok=Xcdr2Codec::read_member_header(b,h);if(ok)check(h.id!=0x0fffffffu&&h.end<=end);break;}
    case 5:{ParameterHeader h;ok=Xcdr1Codec::read_parameter_header(b,h,compat.header);if(ok)check(h.id!=0x0fffffffu&&h.end<=end);break;}
    case 6:{size_t boundary=0;ok=Xcdr2Codec::read_delimited(b,boundary);if(ok)check(boundary<=end);break;}
    case 7:ok=AggregateCodec::read_mutable_with_options(b,member,nullptr,nullptr,0,v==CdrVersion::XCDR1?compat:Xcdr1CompatOptions{});break;
    case 8:{bool present=false;ok=AggregateCodec::read_mutable_union(b,body,select,nullptr,{},present,v==CdrVersion::XCDR1?compat:Xcdr1CompatOptions{});if(!ok)check(!present);break;}
    case 9:{size_t n=999;ok=CollectionCodec::read(b,CollectionKind::SEQUENCE,false,0,128,element,nullptr,n,profile,4);check(ok?n<=128:n==999);break;}
    case 10:{bool p=false;ok=v==CdrVersion::XCDR1?AggregateCodec::read_optional_xcdr1(b,1,p,body,nullptr,Xcdr1MemberTail::EXACT,compat):AggregateCodec::read_optional(b,p,body,nullptr);if(!ok)check(!p);break;}
    case 11:{Encapsulation h;ok=read_encapsulation(b,(flags&32)?WireContext::XTYPES:WireContext::RTPS,h,(flags&64)?RtpsOptionsPolicy::IGNORE_UNASSIGNED:RtpsOptionsPolicy::STRICT);break;}
    case 12:{size_t n=999;ok=CollectionCodec::read(b,CollectionKind::MAP,false,0,128,pair,nullptr,n,profile,9);check(ok?n<=128:n==999);break;}
    case 13:{int32_t x=99;ok=ValueCodec::read_enum(b,x,(flags>>3)%32+1);if(!ok)check(x==99);break;}
    case 14:{uint64_t x=99;ok=ValueCodec::read_bitmask(b,x,(flags>>2)%64+1);if(!ok)check(x==99);break;}
    case 17:{std::array<ValueCodec::Float128,8> a{};for(auto& x:a)x.fill(0xa5);const auto old=a;const size_t n=(flags>>3)%9;ok=ValueCodec::read_float128_array(b,a.data(),n);if(!ok)check(a==old);else for(size_t i=n;i<a.size();++i)check(a[i]==old[i]);break;}
    case 18:{const uint32_t required=1;ok=AggregateCodec::read_mutable_with_options(b,appendable,nullptr,&required,1,v==CdrVersion::XCDR1?compat:Xcdr1CompatOptions{});break;}
    default:{std::vector<uint8_t> dst{42},work(64,0);ok=b.decode_atomic_with_staging(dst,work,[](CdrBuffer& in,std::vector<uint8_t>& s){return ValueCodec::read_primitive_sequence(in,s,1,128)&&in.remaining()==0;});if(!ok)check(dst==std::vector<uint8_t>{42});break;}
    }
    check(b.idle()&&b.position()>=start&&b.position()<=end&&b.remaining()<=end-b.position());
    const Result result{ok,b.position()-start,b.remaining()};
    if(!ok){
        check(b.position()==start&&b.remaining()==size&&b.consume_elements(128)&&!b.consume_elements(1));
        if(start){
            check(b.seek(0));std::vector<uint8_t> probe;
            check(ValueCodec::read_primitive_sequence(b,probe,1,budget)&&probe.size()==budget&&b.position()==budget+4);
            check(std::all_of(probe.begin(),probe.end(),[](uint8_t x){return x==0x41;}));
            check(b.seek(0)&&!ValueCodec::read_primitive_sequence(b,probe,1,budget)&&b.position()==0);
        }
    }
    return result;
}
}
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data,size_t size){
    if(size<2||size>4098)return 0;
    for(auto policy:{StringValidation::Basic,StringValidation::Strict}){
        const auto a=run(data+2,size-2,data[0]%19,data[1],false,policy);
        const auto b=run(data+2,size-2,data[0]%19,data[1],true,policy);
        check(a.ok==b.ok&&a.position==b.position&&a.remaining==b.remaining);
    }
    return 0;
}
