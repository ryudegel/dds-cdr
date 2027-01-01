// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/detail/UnicodeValidation.h"
#include <cstdlib>
#include <stdexcept>
#include <iostream>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
static void word(std::vector<uint8_t>& v,uint32_t x,size_t width,Endianness e){
    for(size_t i=0;i<width;++i)v.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?i:width-1-i))));
}
static void invalid_id(Endianness e){
    for(bool mu:{false,true})for(uint8_t lc=0;lc<8;++lc){
        CdrBuffer b(CdrVersion::XCDR2,e);
        for(uint32_t id:{0x0ffffffeu,0x0fffffffu}){
            std::vector<uint8_t> wire;word(wire,(mu?0x80000000u:0u)|(uint32_t(lc)<<28)|id,4,e);
            if(lc<=3)wire.resize(4+(size_t(1)<<lc),0);
            else {word(wire,1,4,e);wire.resize(8+(lc==6?4u:lc==7?8u:1u),0);}
            check(b.borrow_input(wire.data(),wire.size()));
            MemberHeader h{17,true,3,777};const bool valid=id!=0x0fffffffu;
            check(Xcdr2Codec::read_member_header(b,h)==valid);
            if(valid)check(h.id==id&&h.must_understand==mu&&h.end==wire.size());
            else check(b.position()==0&&b.idle()&&h.id==17&&h.must_understand&&h.length_code==3&&h.end==777);
        }
    }
    for(bool mu:{false,true})for(auto profile:{Xcdr1ParameterProfile::STRICT,Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE}){
        CdrBuffer b(CdrVersion::XCDR1,e);
        for(bool legacy:{false,true}){
            if(legacy&&profile==Xcdr1ParameterProfile::STRICT)continue;
            for(uint32_t id:{0x0ffffffeu,0x0fffffffu}){
                std::vector<uint8_t> wire;word(wire,0x3f03,2,e);word(wire,0,2,e); // ignored PID, budget must roll back on later failure
                word(wire,legacy?0xff01u:0x7f01u,2,e);word(wire,8,2,e);
                word(wire,(mu?0x40000000u:0u)|id,4,e);word(wire,4,4,e);word(wire,7,4,e);
                check(b.configure_decode_budgets(1,64,16)&&b.borrow_input(wire.data(),wire.size()));
                ParameterHeader h{17,true,true,777};const bool valid=id!=0x0fffffffu;
                check(Xcdr1Codec::read_parameter_header(b,h,profile)==valid);
                if(valid)check(h.id==id&&h.must_understand==(mu||legacy)&&!h.sentinel&&h.end==wire.size());
                else check(b.position()==0&&b.idle()&&h.id==17&&h.must_understand&&h.sentinel&&h.end==777&&b.consume_elements(1));
            }
        }
    }
}
struct Message {std::vector<uint8_t> bytes;bool present=false;};
static void reuse(CdrVersion v,Endianness e){
    const size_t n=1048577;
    std::vector<uint8_t> wire(n,0x42);wire[0]=0x55;
    CdrBuffer b(v,e);
    Message dst,workspace;dst.bytes.assign(n,0x99);workspace.bytes.assign(n,0x77);
    auto* a=dst.bytes.data();auto* c=workspace.bytes.data();
    auto decode=[&](CdrBuffer& r,Message& s){s.present=false;s.bytes.resize(n);return r.consume_elements(1)&&r.read_bytes(s.bytes.data(),n)&&r.remaining()==0;};
    check(b.configure_decode_budgets(1,n,16));
    for(int i=0;i<6;++i){
        dst.present=true;workspace.present=true;check(b.borrow_input(wire.data(),wire.size()));
        check(b.decode_atomic_with_staging(dst,workspace,decode));
        check(!dst.present&&dst.bytes==wire&&dst.bytes.data()==(i%2?a:c)&&workspace.bytes.data()==(i%2?c:a)&&b.remaining()==0&&b.idle());
    }
    auto* prior=dst.bytes.data();dst.present=true;
    check(b.borrow_input(wire.data(),wire.size()-1));
    check(!b.decode_atomic_with_staging(dst,workspace,decode)&&dst.bytes.data()==prior&&dst.bytes==wire&&dst.present&&b.position()==0&&b.consume_elements(1)&&b.idle());
    check(b.borrow_input(wire.data(),wire.size()));
    bool threw=false;try{b.decode_atomic_with_staging(dst,workspace,[](CdrBuffer& r,Message& s)->bool{check(r.consume_elements(1)&&r.seek(1));s.present=false;s.bytes.clear();throw std::runtime_error("decode");});}catch(const std::runtime_error&){threw=true;}
    check(threw&&dst.bytes.data()==prior&&dst.bytes==wire&&dst.present&&b.position()==0&&b.consume_elements(1)&&b.idle());
    check(b.borrow_input(wire.data(),wire.size()));bool called=false;
    auto callback=[&](CdrBuffer&,Message&){called=true;return true;};
    check(!b.decode_atomic_with_staging(dst,dst,callback)&&!called&&b.position()==0);
    {CdrBuffer::ReadTransaction outer(b);check(!b.decode_atomic_with_staging(dst,workspace,callback)&&!called);}
    check(b.borrow_input(reinterpret_cast<const uint8_t*>(&workspace),sizeof(workspace)));
    check(!b.decode_atomic_with_staging(dst,workspace,callback)&&!called&&b.position()==0);
    check(b.borrow_input(reinterpret_cast<const uint8_t*>(&dst),sizeof(dst)));
    check(!b.decode_atomic_with_staging(dst,workspace,callback)&&!called&&b.position()==0);
    check(b.borrow_input(wire.data(),wire.size()));
    check(!b.decode_atomic_with_staging(dst,workspace,[](CdrBuffer& r,Message&){return r.push_read_limit(1);})&&b.position()==0&&b.idle()&&dst.bytes.data()==prior);
}
static void unicode(){
    using detail::valid_utf8_string;
    for(size_t offset=0;offset<16;++offset)for(size_t len:{31u,32u,33u,63u,64u,65u,131073u}){
        std::string s(offset+len,'A');check(valid_utf8_string(s.data()+offset,len));
        for(size_t i=0;i<16;++i){
            const size_t at=offset+i; s[at]=0;check(!valid_utf8_string(s.data()+offset,len));s[at]=char(0xff);check(!valid_utf8_string(s.data()+offset,len));
            s[at]=char(0xed);s[at+1]=char(0x95);s[at+2]=char(0x9c);check(valid_utf8_string(s.data()+offset,len));s.replace(at,3,"AAA");
        }
        s.back()=char(0xc2);check(!valid_utf8_string(s.data()+offset,len));
    }
}
int main(){for(auto e:{Endianness::LITTLE,Endianness::BIG}){invalid_id(e);for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})reuse(v,e);}unicode();std::cout<<"review follow-up PASS\n";}
