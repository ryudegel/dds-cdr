// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <stdexcept>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Body{size_t count,width,calls=0;std::vector<uint8_t> data;};
static bool put(CdrBuffer& b,void* ctx){
    auto& s=*static_cast<Body*>(ctx);++s.calls;
    return ValueCodec::write_primitive_sequence(b,s.data.data(),s.count,s.width,s.count);
}
static void word(std::vector<uint8_t>& out,uint32_t value,bool le){
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<uint8_t>(value>>(8u*(le?i:3u-i))));
}
int main(){
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(bool mu:{false,true})
    for(uint8_t lc:{uint8_t(5),uint8_t(6),uint8_t(7)})
    for(size_t n:{size_t(0),size_t(1),size_t(3),size_t(131073)}){
        const size_t w=lc==5?1u:lc==6?4u:8u;
        Body s{n,w,0,std::vector<uint8_t>(n*w,0x51)};
        CdrBuffer b(CdrVersion::XCDR2,e);
        const uint8_t prefix=9;
        check(b.write_bytes(&prefix,1));
        check(AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,put,&s)&&s.calls==1);
        std::vector<uint8_t> expected{prefix,0,0,0};
        word(expected,(mu?0x80000000u:0u)|(static_cast<uint32_t>(lc)<<28)|7u,e==Endianness::LITTLE);
        word(expected,static_cast<uint32_t>(n),e==Endianness::LITTLE);
        expected.insert(expected.end(),s.data.begin(),s.data.end());
        check(b.bytes()==expected);
        CdrSizeCalculator size(CdrVersion::XCDR2);
        check(size.bytes(1)&&size.emheader(lc)&&size.sequence(n,w)&&size.size()==expected.size());
        check(b.borrow_input(expected.data(),expected.size())&&b.seek(1));
        MemberHeader h;
        check(Xcdr2Codec::read_member_header(b,h)&&h.id==7&&h.must_understand==mu&&h.length_code==lc&&h.end==expected.size());
        std::vector<uint8_t> result;
        check(ValueCodec::read_primitive_sequence(b,result,w,n)&&result==s.data&&b.remaining()==0);
        check(b.reset_output()&&b.write_bytes(&prefix,1));
        const auto before=b.bytes();
        auto bad=[](CdrBuffer& buf,void*){const uint32_t count=UINT32_MAX;return buf.write_scalar(&count,4);};
        auto short_body=[](CdrBuffer& buf,void*){const uint8_t x=1;return buf.write_scalar(&x,1);};
        auto throws=[](CdrBuffer& buf,void* p)->bool{check(put(buf,p));throw std::runtime_error("rollback");};
        check(!AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,bad,nullptr)&&b.bytes()==before&&b.position()==1);
        check(!AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,short_body,nullptr)&&b.bytes()==before);
        bool caught=false;
        try{AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,throws,&s);}catch(const std::runtime_error&){caught=true;}
        check(caught&&b.bytes()==before&&b.position()==1&&b.idle());
        {CdrBuffer::WriteTransaction outer(b);check(AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,put,&s));}
        check(b.bytes()==before&&b.position()==1);
        CdrBuffer v1(CdrVersion::XCDR1,e);
        const auto calls=s.calls;
        check(!AggregateCodec::write_mutable_member_reused_length(v1,7,mu,lc,put,&s)&&s.calls==calls);
        check(!AggregateCodec::write_mutable_member_reused_length(b,7,mu,4,put,&s)&&s.calls==calls);
    }
    // REV-12: LC5 can reuse the encoded byte length of strings and
    // DHEADER-delimited aggregates, not just one-byte sequences.
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(bool mu:{false,true})
    for(size_t n:{size_t(0),size_t(1),size_t(65537)})
    for(unsigned kind:{0u,1u,2u,3u}){
        struct Payload {std::string narrow;std::u16string wide;std::vector<uint8_t> data;unsigned kind;};
        Payload value{std::string(n,'A'),std::u16string(n,u'B'),std::vector<uint8_t>(n,0x43),kind};
        auto encode=[](CdrBuffer& buf,void* ctx){
            auto& s=*static_cast<Payload*>(ctx);
            if(s.kind==0)return ValueCodec::write_string(buf,s.narrow,s.narrow.size());
            if(s.kind==1)return ValueCodec::write_wstring(buf,s.wide,s.wide.size());
            auto raw=[](CdrBuffer& out,void* p){auto& v=static_cast<Payload*>(p)->data;return out.write_bytes(v.data(),v.size());};
            if(s.kind==2)return AggregateCodec::write(buf,Extensibility::APPENDABLE,raw,ctx);
            auto members=[](CdrBuffer& out,void* p){
                auto body=[](CdrBuffer& dest,void* q){auto& data=static_cast<Payload*>(q)->data;return dest.write_bytes(data.data(),data.size());};
                return AggregateCodec::write_mutable_member_sized(out,9,false,body,p);
            };
            return AggregateCodec::write(buf,Extensibility::MUTABLE,members,ctx);
        };
        CdrBuffer buffer(CdrVersion::XCDR2,endian);
        check(AggregateCodec::write_mutable_member_reused_length(buffer,7,mu,5,encode,&value));
        std::vector<uint8_t> expected;
        const bool le=endian==Endianness::LITTLE;
        word(expected,(mu?0x80000000u:0u)|0x50000007u,le);
        if(kind==0){
            word(expected,static_cast<uint32_t>(n+1),le);
            expected.insert(expected.end(),n,0x41);expected.push_back(0);
        }else if(kind==1){
            word(expected,static_cast<uint32_t>(n*2),le);
            for(size_t i=0;i<n;++i){expected.push_back(le?0x42:0);expected.push_back(le?0:0x42);}
        }else{
            word(expected,static_cast<uint32_t>(n+(kind==3?8:0)),le);
            if(kind==3){word(expected,0x40000009u,le);word(expected,static_cast<uint32_t>(n),le);}
            expected.insert(expected.end(),value.data.begin(),value.data.end());
        }
        check(buffer.bytes()==expected);
        CdrSizeCalculator size(CdrVersion::XCDR2);
        check(size.emheader(5));
        if(kind==0)check(size.string(n));
        else if(kind==1)check(size.wstring(n));
        else {check(size.dheader());if(kind==3)check(size.sized_member_header(9));check(size.bytes(n));}
        check(size.size()==expected.size());
        check(buffer.borrow_input(expected.data(),expected.size()));
        MemberHeader header;
        check(Xcdr2Codec::read_member_header(buffer,header)&&header.id==7&&header.length_code==5&&header.must_understand==mu&&header.end==expected.size());
        if(kind==0){std::string out;check(ValueCodec::read_string(buffer,out,n)&&out==value.narrow);}
        else if(kind==1){std::u16string out;check(ValueCodec::read_wstring(buffer,out,n)&&out==value.wide);}
        else {
            auto decode=[](CdrBuffer& in,void* p){
                auto& s=*static_cast<Payload*>(p);
                if(s.kind==3){MemberHeader member;if(!Xcdr2Codec::read_member_header(in,member)||member.id!=9||member.end!=in.position()+s.data.size())return false;}
                std::vector<uint8_t> out(s.data.size());
                return in.read_bytes(out.data(),out.size())&&out==s.data;
            };
            check(AggregateCodec::read(buffer,kind==2?Extensibility::APPENDABLE:Extensibility::MUTABLE,decode,&value));
        }
        check(buffer.remaining()==0&&buffer.reset_output());
    }

}
