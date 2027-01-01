// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
static void word(std::vector<uint8_t>& out,uint32_t x,unsigned width,Endianness e){
    for(unsigned i=0;i<width;++i)out.push_back(static_cast<uint8_t>(x>>(8u*(e==Endianness::LITTLE?i:width-1-i))));
}
static void align4(std::vector<uint8_t>& out){while(out.size()%4)out.push_back(0);}
static void member(std::vector<uint8_t>& out,Endianness e,uint32_t id,bool legacy,bool extended,bool padded,const std::vector<uint8_t>& body,unsigned extra=0,bool nonzero=false){
    align4(out);
    const size_t padding=padded?(4-body.size()%4)%4:0;
    const auto length=static_cast<uint32_t>(body.size()+padding+extra);
    if(extended){word(out,legacy?0xff01u:0x7f01u,2,e);word(out,8,2,e);word(out,id,4,e);word(out,length,4,e);}
    else{word(out,id|(legacy?0xc000u:0u),2,e);word(out,length,2,e);}
    out.insert(out.end(),body.begin(),body.end());
    out.insert(out.end(),padding+extra,0);
    if(nonzero&&padding)out.back()=9;
}
static void sentinel(std::vector<uint8_t>& out,Endianness e){align4(out);word(out,0x7f02,2,e);word(out,0,2,e);}
struct State {std::vector<uint8_t> expected;unsigned calls=0;};
static bool get(CdrBuffer& b,void* ctx){
    auto& s=*static_cast<State*>(ctx);++s.calls;
    std::vector<uint8_t> bytes(s.expected.size());
    return b.read_bytes(bytes.data(),bytes.size())&&bytes==s.expected;
}
static MemberResult field(CdrBuffer& b,uint32_t id,void* ctx){return id==5?(get(b,ctx)?MemberResult::HANDLED:MemberResult::ERROR):MemberResult::UNKNOWN;}
static bool disc(CdrBuffer& b,void*){uint8_t d=0;return b.read_scalar(&d,1)&&d==7;}
static bool select(void*,uint32_t& id,BodyCodec& codec){id=5;codec=get;return true;}
static Xcdr1CompatOptions opts(bool legacy,bool padded){return {legacy?Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE:Xcdr1ParameterProfile::STRICT,padded};}
static void matrix(Endianness e){
    CdrBuffer b(CdrVersion::XCDR1,e);const uint32_t required=5;
    for(bool legacy:{false,true})for(bool extended:{false,true})for(bool padded:{false,true})
    for(size_t size:{1u,2u,3u,4u,7u,65537u}){
        if(size>65535&&!extended)continue;
        State s; s.expected.assign(size,0xaa);
        for(unsigned kind=0;kind<3;++kind){
            std::vector<uint8_t> raw;
            // Union branch before discriminator exercises the indexed scan.
            member(raw,e,5,legacy,extended,padded,s.expected);
            if(kind==1)member(raw,e,0,legacy,extended,padded,{7});
            if(kind!=2)sentinel(raw,e);
            for(bool allow_legacy:{false,true})for(bool allow_padded:{false,true}){
                const auto option=opts(allow_legacy,allow_padded);
                const bool ok=(!legacy||allow_legacy)&&(!padded||allow_padded||(kind!=1&&size%4==0));
                check(b.borrow_input(raw.data(),raw.size()));s.calls=0;bool present=false;
                bool actual=false;
                if(kind==0)actual=AggregateCodec::read_mutable_with_options(b,field,&s,&required,1,option);
                else if(kind==1)actual=AggregateCodec::read_mutable_union(b,disc,select,&s,{},present,option);
                else actual=AggregateCodec::read_optional_xcdr1(b,5,present,get,&s,Xcdr1MemberTail::EXACT,option);
                check(actual==ok);
                if(ok){check(b.remaining()==0&&b.idle()&&s.calls==1);if(kind)check(present);}
                else check(b.position()==0&&b.idle()&&!present);
            }
            // Complete sample required; no destination-presence publication on failure.
            for(size_t n:{size_t(0),raw.size()/2,raw.size()-1}){
                check(b.borrow_input(raw.data(),n));bool present=false;
                const auto option=opts(legacy,padded);
                bool actual=kind==0?AggregateCodec::read_mutable_with_options(b,field,&s,&required,1,option):kind==1?AggregateCodec::read_mutable_union(b,disc,select,&s,{},present,option):AggregateCodec::read_optional_xcdr1(b,5,present,get,&s,Xcdr1MemberTail::EXACT,option);
                check(!actual&&b.position()==0&&b.idle()&&!present);
            }
        }
    }
    State s{{0xaa},0};
    for(unsigned bad:{1u,2u})for(unsigned kind=0;kind<3;++kind){
        std::vector<uint8_t> raw;member(raw,e,5,true,false,true,s.expected,bad==2?4u:0u,bad==1);
        if(kind==1)member(raw,e,0,true,false,true,{7});
        if(kind!=2)sentinel(raw,e);
        check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_budgets(2,64,16));
        bool present=false;const auto option=opts(true,true);
        bool actual=kind==0?AggregateCodec::read_mutable_with_options(b,field,&s,&required,1,option):kind==1?AggregateCodec::read_mutable_union(b,disc,select,&s,{},present,option):AggregateCodec::read_optional_xcdr1(b,5,present,get,&s,Xcdr1MemberTail::EXACT,option);
        check(!actual&&!present&&b.position()==0&&b.idle()&&b.consume_elements(2));
    }
    // Unknown legacy members retain MU rejection; absent optional remains absent.
    std::vector<uint8_t> raw;member(raw,e,5,true,false,true,s.expected);member(raw,e,6,true,false,true,{0x22});sentinel(raw,e);
    check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_budgets(3,64,16));
    check(!AggregateCodec::read_mutable_with_options(b,field,&s,&required,1,opts(true,true))&&b.position()==0&&b.consume_elements(3));
    raw.clear();member(raw,e,5,true,false,true,s.expected);member(raw,e,0,true,false,true,{7});member(raw,e,6,true,false,true,{0x22});sentinel(raw,e);
    check(b.borrow_input(raw.data(),raw.size()));bool present=false;
    check(!AggregateCodec::read_mutable_union(b,disc,select,&s,{},present,opts(true,true))&&!present&&b.position()==0&&b.consume_elements(3));
    raw.clear();member(raw,e,5,true,false,true,{});check(b.borrow_input(raw.data(),raw.size()));present=true;s.calls=0;
    check(AggregateCodec::read_optional_xcdr1(b,5,present,get,&s,Xcdr1MemberTail::EXACT,opts(true,true))&&!present&&s.calls==0&&b.remaining()==0);
    // Exception rolls back stream and budget, not external callback state.
    raw.clear();member(raw,e,5,true,false,true,s.expected);sentinel(raw,e);
    check(b.borrow_input(raw.data(),raw.size()));bool threw=false;
    try{AggregateCodec::read_mutable_with_options(b,[](CdrBuffer&,uint32_t,void*)->MemberResult{throw std::runtime_error("callback");},nullptr,nullptr,0,opts(true,true));}catch(const std::runtime_error&){threw=true;}
    check(threw&&b.position()==0&&b.idle()&&b.consume_elements(3));
    // Non-default XCDR1 compatibility options must never enable XCDR2 reads.
    CdrBuffer v2(CdrVersion::XCDR2,e);s.calls=0;present=false;
    check(!AggregateCodec::read_mutable_with_options(v2,field,&s,nullptr,0,opts(true,true))&&s.calls==0);
    check(!AggregateCodec::read_mutable_union(v2,disc,select,&s,{},present,opts(false,true))&&!present);
    check(!AggregateCodec::read_optional_xcdr1(v2,5,present,get,&s,Xcdr1MemberTail::EXACT,{}));
}
int main(){matrix(Endianness::LITTLE);matrix(Endianness::BIG);std::cout<<"XCDR1 compatibility options PASS\n";}
