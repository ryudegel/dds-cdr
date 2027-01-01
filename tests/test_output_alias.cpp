// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <array>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
template<class T,class Decode>
static void reject_alias(CdrBuffer& b,T initial,Decode decode){
    const auto wire=b.bytes();
    struct Sample {std::array<uint8_t,64> wire{};T output;};
    Sample sample{{},initial};
    check(wire.size()<=sample.wire.size());
    std::memcpy(sample.wire.data(),wire.data(),wire.size());
    std::array<uint8_t,sizeof(T)> before{};
    std::memcpy(before.data(),&sample.output,sizeof(T));
    check(b.borrow_input(reinterpret_cast<const uint8_t*>(&sample),sizeof(sample))&&b.set_payload_end(wire.size()));
    check(!decode(sample.output)&&b.position()==0&&b.remaining()==wire.size());
    check(std::memcmp(before.data(),&sample.output,sizeof(T))==0);
    T independent=initial;
    check(decode(independent));
    check(b.reset_output());
}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);
        check(ValueCodec::write_bool(b,true));
        reject_alias(b,false,[&](bool& out){return ValueCodec::read_bool(b,out);});
        for(unsigned bits:{8u,16u,32u}){
            check(ValueCodec::write_enum(b,-2,bits));
            reject_alias(b,int32_t(99),[&](int32_t& out){return ValueCodec::read_enum(b,out,bits);});
        }
        for(unsigned bits:{8u,16u,32u,64u}){
            check(ValueCodec::write_bitmask(b,7,bits));
            reject_alias(b,uint64_t(99),[&](uint64_t& out){return ValueCodec::read_bitmask(b,out,bits);});
        }
        check(ValueCodec::write_bool(b,true));
        size_t atomic_calls=0;
        reject_alias(b,false,[&](bool& out){return b.decode_atomic(out,[&](CdrBuffer& in,bool& staged){++atomic_calls;return ValueCodec::read_bool(in,staged);});});
        check(atomic_calls==1);
        size_t calls=0;
        auto put=[](CdrBuffer& buf,size_t,void*){uint32_t x=7;return buf.write_scalar(&x,4);};
        auto get=[](CdrBuffer& buf,size_t,void* ctx){++*static_cast<size_t*>(ctx);uint32_t x=0;return buf.read_scalar(&x,4)&&x==7;};
        check(CollectionCodec::write(b,CollectionKind::SEQUENCE,true,1,1,put,nullptr));
        reject_alias(b,size_t(99),[&](size_t& out){return CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,1,get,&calls,out);});
        check(calls==1);
        if(v==CdrVersion::XCDR1){
            check(Xcdr1Codec::write_parameter_header(b,1,false,0));
            ParameterHeader ph;ph.id=99;
            reject_alias(b,ph,[&](ParameterHeader& out){return Xcdr1Codec::read_parameter_header(b,out);});
            check(AggregateCodec::write_optional_xcdr1(b,1,false,0,nullptr,nullptr));
            reject_alias(b,true,[&](bool& out){return AggregateCodec::read_optional_xcdr1(b,1,out,nullptr,nullptr);});
        }else{
            size_t marker=0;
            check(Xcdr2Codec::begin_delimited(b,marker)&&Xcdr2Codec::end_delimited(b,marker));
            reject_alias(b,size_t(99),[&](size_t& out){return Xcdr2Codec::read_delimited(b,out);});
            const uint8_t one=1;
            check(Xcdr2Codec::write_member_header(b,1,false,0)&&b.write_bytes(&one,1));
            MemberHeader mh;mh.id=99;
            reject_alias(b,mh,[&](MemberHeader& out){return Xcdr2Codec::read_member_header(b,out);});
            check(AggregateCodec::write_optional(b,false,nullptr,nullptr));
            reject_alias(b,true,[&](bool& out){return AggregateCodec::read_optional(b,out,nullptr,nullptr);});
        }
        // Strings are genuine owning objects. Their backing allocation may
        // contain the borrowed wire sample; publishing by swap would free it.
        for(size_t length:{size_t(1),size_t(100)}){
            const std::string text(length,'A');
            check(ValueCodec::write_string(b,text,length));
            const auto wire=b.bytes();
            std::string aliased(wire.begin(),wire.end());
            const auto before=aliased;
            check(b.borrow_input(reinterpret_cast<const uint8_t*>(aliased.data()),aliased.size()));
            check(!ValueCodec::read_string(b,aliased,length)&&b.position()==0&&aliased==before);
            std::string independent;
            check(ValueCodec::read_string(b,independent,length)&&independent==text&&b.remaining()==0);
            check(b.reset_output());
            const std::u16string wide(length,u'A');
            check(ValueCodec::write_wstring(b,wide,length));
            const auto wide_wire=b.bytes();
            check(wide_wire.size()%sizeof(char16_t)==0);
            std::u16string wide_alias(wide_wire.size()/sizeof(char16_t),u'\0');
            std::memcpy(wide_alias.data(),wide_wire.data(),wide_wire.size());
            const auto wide_before=wide_alias;
            check(b.borrow_input(reinterpret_cast<const uint8_t*>(wide_alias.data()),wide_wire.size()));
            check(!ValueCodec::read_wstring(b,wide_alias,length)&&b.position()==0&&wide_alias==wide_before);
            std::u16string wide_independent;
            check(ValueCodec::read_wstring(b,wide_independent,length)&&wide_independent==wide&&b.remaining()==0);
            check(b.reset_output());
        }
    }
}
