// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Encapsulation.h"
#include <cstdlib>
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);CdrSizeCalculator s(v);
        uint8_t x=1;uint64_t a[]={1,2};
        check(write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS)&&s.encapsulation());
        check(b.write_scalar(&x,1)&&s.scalar(1));
        check(ValueCodec::write_string(b,"abcd",4)&&s.string(4));
        check(ValueCodec::write_primitive_sequence(b,a,2,8,2)&&s.sequence(2,8));
        check(b.bytes().size()==s.size());
        check(s.size()==(v==CdrVersion::XCDR1?44u:40u));
    }
    CdrSizeCalculator s(CdrVersion::XCDR2,8);
    check(!s.sequence(2,8)&&s.size()==0);
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(CdrVersion::XCDR2,e);
        CdrSizeCalculator c(CdrVersion::XCDR2);
        size_t outer=0,inner=0;
        check(Xcdr2Codec::begin_delimited(b,outer)&&c.dheader());
        check(Xcdr2Codec::write_member_header(b,1,false,4,12)&&c.emheader(4));
        check(Xcdr2Codec::begin_delimited(b,inner)&&c.dheader());
        check(ValueCodec::write_string(b,"abc",3)&&c.string(3));
        check(Xcdr2Codec::end_delimited(b,inner)&&Xcdr2Codec::end_delimited(b,outer));
        check(b.bytes().size()==c.size()&&c.size()==24);
        auto fail=[](CdrBuffer& buf,void*){uint32_t x=1;buf.write_scalar(&x,4);return false;};
        const auto before=b.bytes();
        check(!AggregateCodec::write(b,Extensibility::APPENDABLE,fail,nullptr));
        check(b.bytes()==before&&b.position()==before.size());
    }
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(CdrVersion::XCDR1,e);
        CdrSizeCalculator c(CdrVersion::XCDR1);
        auto put=[](CdrBuffer& buf,void*){uint64_t x=1;return buf.write_scalar(&x,8);};
        check(AggregateCodec::write_mutable_member(b,1,false,8,put,nullptr));
        check(c.parameter_header(1,8));
        {CdrSizeCalculator::ScopedOrigin origin(c);check(c.scalar(8));}
        check(b.bytes().size()==c.size()&&c.size()==12);
    }
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);CdrSizeCalculator c(v);
        uint8_t x=1;
        check(b.write_scalar(&x,1)&&c.scalar(1));
        check(ValueCodec::write_wstring(b,u"AB",2)&&c.wstring(2));
        check(b.bytes().size()==c.size()&&c.size()==12);
        check(ValueCodec::write_wstring(b,u"",0)&&c.wstring(0));
        check(b.bytes().size()==c.size()&&c.size()==16);
    }
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        for(size_t length=1;length<=4;++length){
            CdrSizeCalculator c(v);
            CdrBuffer b(v,e);
            const uint8_t octets[]={1,2,3,4};
            check(write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS)&&c.encapsulation());
            check(b.write_bytes(octets,length)&&c.bytes(length));
            check(finish_rtps_encapsulation(b)&&c.finish_rtps_encapsulation()&&b.bytes().size()==c.size());
        }
        CdrSizeCalculator c(v);CdrBuffer b(v,e);
        for(unsigned bits:{1u,8u,9u,16u,17u,32u})check(ValueCodec::write_enum(b,1,bits)&&c.enum_value(bits));
        for(unsigned bits:{1u,8u,9u,16u,17u,32u,33u,64u})check(ValueCodec::write_bitmask(b,1,bits)&&c.bitmask_value(bits));
        if(v==CdrVersion::XCDR1)check(Xcdr1Codec::write_sentinel(b)&&c.sentinel()&&!c.optional_xcdr2());
        else check(AggregateCodec::write_optional(b,false,nullptr,nullptr)&&c.optional_xcdr2()&&!c.sentinel());
        check(b.bytes().size()==c.size());
    }
    // G2-03: raw data is not an encapsulation, even when it occupies
    // four or more bytes. Failed header accounting cannot set the state.
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2}){
        for(size_t n:{size_t(0),size_t(4),size_t(5),size_t(8)}){
            CdrSizeCalculator raw(v);
            check(raw.bytes(n)&&!raw.finish_rtps_encapsulation()&&raw.size()==n);
        }
        CdrSizeCalculator invalid(v,3);
        check(!invalid.encapsulation()&&!invalid.finish_rtps_encapsulation()&&invalid.size()==0);
        CdrSizeCalculator valid(v,8);
        check(valid.encapsulation()&&!valid.encapsulation()&&!valid.string(0)&&valid.size()==4);
        check(valid.bytes(1)&&valid.finish_rtps_encapsulation()&&valid.size()==8);
    }
    CdrSizeCalculator tight(CdrVersion::XCDR1,7);
    check(tight.encapsulation()&&tight.scalar(1)&&!tight.finish_rtps_encapsulation()&&tight.size()==5);
    CdrSizeCalculator small(CdrVersion::XCDR2,7);
    check(!small.wstring(2)&&small.size()==0);
}
