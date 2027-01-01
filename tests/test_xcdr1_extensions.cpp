// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/AggregateCodec.h"
#include <cstdlib>
#include <string>
#include "dds/cdr/ValueCodec.h"
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
static void word(std::vector<uint8_t>& out,uint32_t x,unsigned width,bool le){
    for(unsigned i=0;i<width;++i)out.push_back(static_cast<uint8_t>(x>>(8*(le?i:width-1-i))));
}
static void header(std::vector<uint8_t>& out,uint32_t pid,uint32_t len,bool le){
    while(out.size()%4)out.push_back(0);
    word(out,pid,2,le);word(out,len,2,le);
}
static bool get(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4)&&x==7;}
static MemberResult read_member(CdrBuffer& b,uint32_t id,void* ctx){
    return id==1&&get(b,ctx)?MemberResult::HANDLED:MemberResult::ERROR;
}
static MemberResult string_member(CdrBuffer& b,uint32_t id,void* ctx){
    if(id!=1)return MemberResult::UNKNOWN;
    return ValueCodec::read_string(b,*static_cast<std::string*>(ctx),32)?MemberResult::HANDLED:MemberResult::ERROR;
}
static void compatibility(Endianness e){
    const bool le=e==Endianness::LITTLE;
    const uint32_t required[]={1};
    CdrBuffer b(CdrVersion::XCDR1,e);
    for(bool extended:{false,true}){
        std::vector<uint8_t> raw;
        if(extended){header(raw,0xff01,8,le);word(raw,1,4,le);word(raw,4,4,le);}
        else header(raw,0xc001,4,le);
        word(raw,7,4,le);header(raw,0x3f02,0,le);
        check(b.borrow_input(raw.data(),raw.size()));
        check(!AggregateCodec::read_mutable(b,read_member,nullptr,required,1)&&b.position()==0);
        check(AggregateCodec::read_mutable(b,read_member,nullptr,required,1,Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE)&&b.remaining()==0);
        for(size_t n=0;n<raw.size();++n){
            check(b.borrow_input(raw.data(),n));
            check(!AggregateCodec::read_mutable(b,read_member,nullptr,required,1,Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE)&&b.position()==0);
        }
    }
    for(unsigned bad=0;bad<3;++bad){
        std::vector<uint8_t> raw;header(raw,1,bad==2?12u:8u,le);
        word(raw,1,4,le);raw.push_back(0);raw.insert(raw.end(),3,0);
        if(bad==1)raw.back()=9;
        if(bad==2)raw.insert(raw.end(),4,0);
        header(raw,0x7f02,0,le);
        std::string value;
        check(b.borrow_input(raw.data(),raw.size()));
        check(!AggregateCodec::read_mutable(b,string_member,&value,required,1)&&b.position()==0);
        const bool ok=AggregateCodec::read_mutable(b,string_member,&value,required,1,Xcdr1MutableProfile::PADDED_LENGTH);
        check(ok==(bad==0));check(ok?b.remaining()==0:b.position()==0);
    }
    // Unknown required member must not become ignorable.
    std::vector<uint8_t> raw;header(raw,0xc002,4,le);word(raw,7,4,le);header(raw,0x3f02,0,le);
    std::string value;
    check(b.borrow_input(raw.data(),raw.size()));
    check(!AggregateCodec::read_mutable(b,string_member,&value,nullptr,0,Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE)&&b.position()==0);
    raw.clear();header(raw,0xff01,8,le);word(raw,2,4,le);word(raw,4,4,le);word(raw,7,4,le);header(raw,0x3f02,0,le);
    check(b.borrow_input(raw.data(),raw.size()));
    check(!AggregateCodec::read_mutable(b,string_member,&value,nullptr,0,Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE)&&b.position()==0);
    CdrBuffer v2(CdrVersion::XCDR2,e);
    check(!AggregateCodec::read_mutable(v2,string_member,&value,nullptr,0,Xcdr1MutableProfile::PADDED_LENGTH));
}
int main(){
    compatibility(Endianness::LITTLE);compatibility(Endianness::BIG);
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        const bool le=e==Endianness::LITTLE;
        for(unsigned kind=0;kind<8;++kind)
        for(bool mu:{false,true}){
            std::vector<uint8_t> raw;
            if(kind<6){
                // Vendor PIDs with marker-like low bits are not OMG markers.
                const uint32_t pids[]={0x8005,0x8000,0xbf01,0xbf02,0xbf03,0x3fff};
                header(raw,pids[kind]|(mu?0x4000u:0u),3,le);
            }else{
                // Test both outer MU values independently of the inner MU.
                header(raw,kind==6?0x3f01:0x7f01,8,le);
                word(raw,0x80012345u|(mu?0x40000000u:0u),4,le);
                word(raw,3,4,le);
            }
            raw.insert(raw.end(),{0x11,0x22,0x33});
            header(raw,1,4,le);word(raw,7,4,le);
            header(raw,0x7f02,0,le);
            CdrBuffer b(CdrVersion::XCDR1,e);
            check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(2,16));
            check(AggregateCodec::read_mutable(b,read_member,nullptr)==!mu);
            if(mu)check(b.position()==0&&b.consume_elements(2));
            else check(b.remaining()==0&&!b.consume_elements(1));
            // Direct reader with zero skip budget must restore cursor, header,
            // and budget; neither the unknown extension nor next member leaks.
            check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(0,16));
            ParameterHeader h;h.id=99;h.end=123;
            check(!Xcdr1Codec::read_parameter_header(b,h)&&h.id==99&&h.end==123&&b.position()==0);
            check(b.configure_decode_limits(1,16));
            if(!mu){
                check(Xcdr1Codec::read_parameter_header(b,h)&&h.id==1&&!h.must_understand&&!h.sentinel);
                check(get(b,nullptr)&&b.position()==h.end&&!b.consume_elements(1));
                check(Xcdr1Codec::read_parameter_header(b,h)&&h.sentinel&&b.remaining()==0);
            }
            for(size_t n=0;n<raw.size();++n){
                check(b.borrow_input(raw.data(),n)&&b.configure_decode_limits(2,16));
                check(!AggregateCodec::read_mutable(b,read_member,nullptr)&&b.position()==0&&b.consume_elements(2));
            }
            check(b.reset_output());
        }
        // 0x3f04 is a reserved *short PID* but a valid extended member ID.
        std::vector<uint8_t> known;
        header(known,0x7f01,8,le);word(known,0x00003f04,4,le);word(known,4,4,le);word(known,7,4,le);
        CdrBuffer b(CdrVersion::XCDR1,e);
        check(b.borrow_input(known.data(),known.size()));
        ParameterHeader h;
        check(Xcdr1Codec::read_parameter_header(b,h)&&h.id==0x3f04&&!h.must_understand&&h.end==known.size());
        check(b.reset_output());
        // R26-08: recognized PID_EXTENDED has an exactly eight-byte
        // extension in both supported profiles, not an extensible header.
        for(auto profile:{Xcdr1ParameterProfile::STRICT,Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE})
        for(uint32_t length:{0u,4u,7u,8u,9u,12u,65535u}){
            std::vector<uint8_t> raw;
            header(raw,profile==Xcdr1ParameterProfile::STRICT?0x7f01u:0xff01u,length,le);
            word(raw,1,4,le);word(raw,4,4,le);word(raw,7,4,le);
            check(b.borrow_input(raw.data(),raw.size()));
            h={99,true,true,123};
            const bool ok=Xcdr1Codec::read_parameter_header(b,h,profile);
            check(ok==(length==8));
            if(ok)check(h.id==1&&h.end==16&&b.position()==12&&get(b,nullptr));
            else check(h.id==99&&h.must_understand&&h.sentinel&&h.end==123&&b.position()==0);
        }
        // Unsupported future flag bits, malformed slength, oversized llength.
        for(unsigned kind=0;kind<3;++kind){
            std::vector<uint8_t> raw;
            header(raw,0x7f01,kind==1?4u:8u,le);
            word(raw,kind==0?0x10000001u:0x80000001u,4,le);
            word(raw,kind==2?0xffffffffu:0u,4,le);
            header(raw,0x7f02,0,le);
            check(b.borrow_input(raw.data(),raw.size()));
            h.id=99;check(!Xcdr1Codec::read_parameter_header(b,h)&&h.id==99&&b.position()==0);
            check(b.reset_output());
        }
    }
}
